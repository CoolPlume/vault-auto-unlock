#import "app/macos/SwiftUI/OPAFrontendBridge.h"
#import "app/macos/SwiftUI/OPALocalization.h"
#import "application/launch/launch_plan.h"
#import "platform/macos/management_window_macos.h"
#import "platform/macos/resident_surface_macos.h"
#import "platform/macos/ui_smoke_mode_macos.h"

#import <AppKit/AppKit.h>
#import <UserNotifications/UserNotifications.h>

#import "VaultAutoUnlock-Swift.h"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <functional>
#include <memory>
#include <string>
#include <utility>

namespace {

NSString* const kBundleIdentifier = @"com.ziruo.vaultautounlock";
NSString* const kShowNotification = @"com.ziruo.vaultautounlock.show";
NSString* const kResidentNotification = @"com.ziruo.vaultautounlock.resident";
NSString* const kStartupNotification = @"com.ziruo.vaultautounlock.startup";
NSString* const kFocusPasswordKey = @"focusPassword";

NSString* RuntimeBundleIdentifier() {
    NSString* identifier = NSBundle.mainBundle.bundleIdentifier;
    return identifier.length != 0 ? identifier : kBundleIdentifier;
}

std::string ToUtf8(NSString* value) {
    if (value == nil || value.UTF8String == nullptr) {
        return {};
    }
    return std::string(value.UTF8String);
}

NSRunningApplication* ExistingApplication() {
    if (opa::macos::IsMacUiSmokeTestMode()) {
        return nil;
    }
    const pid_t current = NSProcessInfo.processInfo.processIdentifier;
    NSString* identifier = RuntimeBundleIdentifier();
    for (NSRunningApplication* application in
         NSWorkspace.sharedWorkspace.runningApplications) {
        if (application.terminated ||
            application.processIdentifier == current) {
            continue;
        }
        if ([application.bundleIdentifier isEqualToString:identifier]) {
            return application;
        }
    }
    return nil;
}

void DeliverNotification(NSString* title, NSString* message) {
    UNMutableNotificationContent* content =
        [[UNMutableNotificationContent alloc] init];
    content.title = title;
    content.body = message;
    content.sound = nil;
    UNNotificationRequest* request = [UNNotificationRequest
        requestWithIdentifier:NSUUID.UUID.UUIDString
                      content:content
                      trigger:nil];
    [UNUserNotificationCenter.currentNotificationCenter
        addNotificationRequest:request
         withCompletionHandler:nil];
}

void ShowBackgroundNotification(
    NSString* title,
    NSString* message,
    const bool mayRequestAuthorization = false) {
    if (opa::macos::IsMacUiSmokeTestMode()) {
        return;
    }
    UNUserNotificationCenter* center =
        UNUserNotificationCenter.currentNotificationCenter;
    [center getNotificationSettingsWithCompletionHandler:
        ^(UNNotificationSettings* settings) {
            if (settings.authorizationStatus ==
                    UNAuthorizationStatusAuthorized ||
                settings.authorizationStatus ==
                    UNAuthorizationStatusProvisional) {
                DeliverNotification(title, message);
                return;
            }
            if (!mayRequestAuthorization ||
                settings.authorizationStatus !=
                    UNAuthorizationStatusNotDetermined) {
                return;
            }
            [center requestAuthorizationWithOptions:UNAuthorizationOptionAlert
                                  completionHandler:
                ^(BOOL granted, NSError* error) {
                    static_cast<void>(error);
                    if (granted) {
                        DeliverNotification(title, message);
                    }
                }];
        }];
}

}  // namespace

@interface OPASwiftUIApplicationDelegate
    : NSObject <NSApplicationDelegate, NSWindowDelegate,
                UNUserNotificationCenterDelegate>

- (instancetype)initWithOptions:(opa::macos::ManagementWindowOptions)options;
- (int)exitCode;
- (void)installEventHandlers;
- (void)configureInitialMode;
- (void)showManagementWindow:(id)sender;
- (void)showResidentSurface;
- (void)updateResidentSurface;
- (void)beginStartupSequence;
- (void)stopApplicationWithCode:(int)code;
- (void)beginCloseFlowForDirectQuit:(BOOL)directQuit;
- (void)beginApplicationShutdown;
- (void)completeUninstallPreparation;
- (void)showAboutPanel:(id)sender;

@end

@implementation OPASwiftUIApplicationDelegate {
    opa::macos::ManagementWindowOptions _options;
    OPAFrontendBridge* _bridge;
    NSWindow* _window;
    std::unique_ptr<opa::macos::MacResidentSurface> _residentSurface;
    BOOL _shutdownStarted;
    BOOL _shutdownDrained;
    BOOL _initialModeConfigured;
    BOOL _startupSequenceActive;
    BOOL _closeFlowActive;
    BOOL _exitConfirmed;
    BOOL _terminationReplyPending;
    std::shared_ptr<std::atomic_bool> _shutdownDeadline;
    int _exitCode;
}

- (instancetype)initWithOptions:(opa::macos::ManagementWindowOptions)options {
    self = [super init];
    if (self != nil) {
        _options = options;
        _bridge = [[OPAFrontendBridge alloc]
            initWithFocusPassword:options.focusPassword];
        __weak OPASwiftUIApplicationDelegate* weakSelf = self;
        opa::macos::ResidentSurfaceActions actions;
        actions.refresh = [weakSelf] {
            OPASwiftUIApplicationDelegate* strongSelf = weakSelf;
            if (strongSelf != nil) {
                [strongSelf->_bridge refresh];
                [strongSelf updateResidentSurface];
            }
        };
        actions.openManagementWindow = [weakSelf] {
            [weakSelf showManagementWindow:nil];
        };
        actions.unlockNow = [weakSelf] {
            OPASwiftUIApplicationDelegate* strongSelf = weakSelf;
            if (strongSelf != nil) {
                [strongSelf->_bridge startResidentUnlock];
                [strongSelf updateResidentSurface];
            }
        };
        actions.directQuit = [] {
            [NSApp terminate:nil];
        };
        _residentSurface =
            std::make_unique<opa::macos::MacResidentSurface>(
                std::move(actions));
        _bridge.unlockDidComplete = ^(
            BOOL succeeded,
            NSInteger exitCode,
            BOOL loginStartup,
            BOOL residentSurface,
            BOOL exitWhenComplete,
            NSString* message) {
                OPASwiftUIApplicationDelegate* strongSelf = weakSelf;
                if (strongSelf == nil || strongSelf->_shutdownStarted) {
                    return;
                }
                [strongSelf updateResidentSurface];
                if ((loginStartup && !succeeded) || residentSurface) {
                    ShowBackgroundNotification(
                        succeeded ? OPA_LOCALIZED(@"自动解锁已完成") : OPA_LOCALIZED(@"自动解锁失败"),
                        message,
                        residentSurface && !succeeded);
                }
                if (exitWhenComplete) {
                    dispatch_after(
                        dispatch_time(
                            DISPATCH_TIME_NOW,
                            static_cast<int64_t>(500 * NSEC_PER_MSEC)),
                        dispatch_get_main_queue(), ^{
                            [strongSelf stopApplicationWithCode:
                                static_cast<int>(exitCode)];
                        });
                }
            };
        _bridge.uninstallDidComplete = ^{
            [weakSelf completeUninstallPreparation];
        };
    }
    return self;
}

- (void)dealloc {
    [NSDistributedNotificationCenter.defaultCenter removeObserver:self];
    [NSAppleEventManager.sharedAppleEventManager
        removeEventHandlerForEventClass:kCoreEventClass
                              andEventID:kAEOpenApplication];
}

- (int)exitCode {
    return _exitCode;
}

- (void)installEventHandlers {
    [NSAppleEventManager.sharedAppleEventManager
        setEventHandler:self
            andSelector:@selector(handleOpenApplication:withReplyEvent:)
          forEventClass:kCoreEventClass
             andEventID:kAEOpenApplication];
}

- (void)applicationWillFinishLaunching:(NSNotification*)notification {
    static_cast<void>(notification);
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    NSString* iconPath = [NSBundle.mainBundle pathForResource:@"AppIcon"
                                                       ofType:@"icns"];
    if (iconPath != nil) {
        NSApp.applicationIconImage =
            [[NSImage alloc] initWithContentsOfFile:iconPath];
    }
    [self createApplicationMenu];
    if (!opa::macos::IsMacUiSmokeTestMode()) {
        UNUserNotificationCenter.currentNotificationCenter.delegate = self;
        NSDistributedNotificationCenter* center =
            NSDistributedNotificationCenter.defaultCenter;
        [center addObserver:self
                   selector:@selector(showFromExternalRequest:)
                       name:kShowNotification
                 object:RuntimeBundleIdentifier()];
        [center addObserver:self
                   selector:@selector(residentFromExternalRequest:)
                       name:kResidentNotification
                 object:RuntimeBundleIdentifier()];
        [center addObserver:self
                   selector:@selector(startupFromExternalRequest:)
                       name:kStartupNotification
                 object:RuntimeBundleIdentifier()];
    }
}

- (void)applicationDidFinishLaunching:(NSNotification*)notification {
    static_cast<void>(notification);
    __weak OPASwiftUIApplicationDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(150 * NSEC_PER_MSEC)),
        dispatch_get_main_queue(), ^{
            [weakSelf configureInitialMode];
        });
}

- (void)handleOpenApplication:(NSAppleEventDescriptor*)event
               withReplyEvent:(NSAppleEventDescriptor*)reply {
    static_cast<void>(reply);
    if (_shutdownStarted) {
        return;
    }
    const BOOL loginItem =
        _options.detectLoginItemLaunch &&
        [event paramDescriptorForKeyword:keyAELaunchedAsLogInItem] != nil;
    if (loginItem) {
        _options.startupMode = true;
    }
    if (!_initialModeConfigured) {
        [self configureInitialMode];
    } else if (loginItem) {
        [self beginStartupSequence];
    } else {
        [self showManagementWindow:nil];
    }
}

- (void)configureInitialMode {
    if (_initialModeConfigured || _shutdownStarted) {
        return;
    }
    _initialModeConfigured = YES;
    [_bridge load];
    if (_options.startupMode) {
        [self beginStartupSequence];
        return;
    }
    if (_options.startHidden) {
        [self showResidentSurface];
        return;
    }
    [self showManagementWindow:nil];
}

- (BOOL)applicationShouldHandleReopen:(NSApplication*)sender
                    hasVisibleWindows:(BOOL)flag {
    static_cast<void>(sender);
    static_cast<void>(flag);
    [self showManagementWindow:nil];
    return YES;
}

- (NSApplicationTerminateReply)applicationShouldTerminate:
    (NSApplication*)sender {
    static_cast<void>(sender);
    if (_shutdownDrained) {
        return NSTerminateNow;
    }
    if (_shutdownStarted) {
        return NSTerminateLater;
    }
    _terminationReplyPending = YES;
    if (_exitConfirmed) {
        [self beginApplicationShutdown];
    } else {
        [self beginCloseFlowForDirectQuit:YES];
    }
    return NSTerminateLater;
}

- (BOOL)windowShouldClose:(NSWindow*)sender {
    static_cast<void>(sender);
    [self beginCloseFlowForDirectQuit:NO];
    return NO;
}

- (void)beginCloseFlowForDirectQuit:(const BOOL)directQuit {
    if (_closeFlowActive || _shutdownStarted) {
        return;
    }
    _closeFlowActive = YES;

    OPAFrontendSnapshot* snapshot = [_bridge snapshot];
    if (snapshot.dirty) {
        [self showManagementWindow:nil];
        NSAlert* unsaved = [[NSAlert alloc] init];
        unsaved.alertStyle = NSAlertStyleWarning;
        unsaved.messageText = OPA_LOCALIZED(@"存在未保存的修改");
        unsaved.informativeText = OPA_LOCALIZED(@"关闭前要保存这些设置吗？");
        [unsaved addButtonWithTitle:OPA_LOCALIZED(@"保存")];
        [unsaved addButtonWithTitle:OPA_LOCALIZED(@"放弃修改")];
        [unsaved addButtonWithTitle:OPA_LOCALIZED(@"取消")];
        const NSModalResponse response = [unsaved runModal];
        if (response == NSAlertFirstButtonReturn) {
            if (![_bridge saveDraft]) {
                NSAlert* failure = [[NSAlert alloc] init];
                failure.alertStyle = NSAlertStyleWarning;
                failure.messageText = OPA_LOCALIZED(@"无法保存设置");
                failure.informativeText =
                    OPA_LOCALIZED(@"请修正密码确认或其他无效设置后再试。");
                [failure runModal];
                _closeFlowActive = NO;
                if (_terminationReplyPending) {
                    _terminationReplyPending = NO;
                    [NSApp replyToApplicationShouldTerminate:NO];
                }
                return;
            }
        } else if (response == NSAlertSecondButtonReturn) {
            [_bridge discardDraft];
        } else {
            _closeFlowActive = NO;
            if (_terminationReplyPending) {
                _terminationReplyPending = NO;
                [NSApp replyToApplicationShouldTerminate:NO];
            }
            return;
        }
    }

    if (directQuit) {
        static_cast<void>([_bridge
            decideCloseForDirectQuit:YES
                   selectedPreference:OPAFrontendClosePreferenceAsk
                         hasSelection:NO
                    rememberSelection:NO]);
        _closeFlowActive = NO;
        _exitConfirmed = YES;
        [self beginApplicationShutdown];
        return;
    }

    OPAFrontendCloseDisposition disposition = [_bridge
        decideCloseForDirectQuit:NO
               selectedPreference:OPAFrontendClosePreferenceAsk
                     hasSelection:NO
                rememberSelection:NO];
    if (disposition == OPAFrontendCloseDispositionAsk) {
        NSAlert* choice = [[NSAlert alloc] init];
        choice.alertStyle = NSAlertStyleInformational;
        choice.messageText = OPA_LOCALIZED(@"关闭管理窗口");
        choice.informativeText = OPA_LOCALIZED(@"请选择退出程序或继续驻留在菜单栏。");
        [choice addButtonWithTitle:OPA_LOCALIZED(@"驻留菜单栏")];
        [choice addButtonWithTitle:OPA_LOCALIZED(@"退出程序")];
        [choice addButtonWithTitle:OPA_LOCALIZED(@"取消")];
        snapshot = [_bridge snapshot];
        if (snapshot.settingsUsable) {
            choice.showsSuppressionButton = YES;
            choice.suppressionButton.title = OPA_LOCALIZED(@"记住此选择");
        }
        const NSModalResponse response = [choice runModal];
        if (response == NSAlertThirdButtonReturn) {
            _closeFlowActive = NO;
            return;
        }
        const OPAFrontendClosePreference selected =
            response == NSAlertFirstButtonReturn
                ? OPAFrontendClosePreferenceResident
                : OPAFrontendClosePreferenceExit;
        disposition = [_bridge
            decideCloseForDirectQuit:NO
                   selectedPreference:selected
                         hasSelection:YES
                    rememberSelection:
                        choice.suppressionButton.state == NSControlStateValueOn];
    }

    _closeFlowActive = NO;
    if (disposition == OPAFrontendCloseDispositionResident) {
        [self showResidentSurface];
        return;
    }
    _exitConfirmed = YES;
    [NSApp terminate:self];
}

- (void)beginStartupSequence {
    if (_startupSequenceActive || _shutdownStarted) {
        return;
    }
    _startupSequenceActive = YES;
    OPAFrontendSnapshot* snapshot = [_bridge snapshot];
    if (!snapshot.settingsUsable || !snapshot.settingsExist) {
        static_cast<void>([_bridge recordLastResult:@"startup_settings_unavailable"]);
        ShowBackgroundNotification(
            OPA_LOCALIZED(@"无法执行登录后操作"),
            OPA_LOCALIZED(@"设置文件不存在或无法使用。"));
        __weak OPASwiftUIApplicationDelegate* weakSelf = self;
        dispatch_after(
            dispatch_time(DISPATCH_TIME_NOW, 750 * NSEC_PER_MSEC),
            dispatch_get_main_queue(), ^{
                [weakSelf stopApplicationWithCode:4];
            });
        return;
    }

    opa::domain::AppSettings startupSettings;
    startupSettings.loginUnlock = snapshot.loginUnlock;
    startupSettings.residentStartup = snapshot.residentStartup;
    startupSettings.plaintextRiskAcknowledged =
        snapshot.plaintextRiskAcknowledged;
    const opa::application::StartupPlan plan =
        opa::application::PlanStartup(startupSettings);
    if (snapshot.loginUnlock && !snapshot.plaintextRiskAcknowledged) {
        static_cast<void>([_bridge
            recordLastResult:@"plaintext_risk_acknowledgement_required"]);
        ShowBackgroundNotification(
            OPA_LOCALIZED(@"自动解锁已暂停"),
            OPA_LOCALIZED(@"请先打开 Vault Auto Unlock，确认明文密码存储风险。"));
        if (plan.residentMode) {
            [self showResidentSurface];
        } else {
            [self stopApplicationWithCode:4];
        }
        return;
    }
    if (!plan.automaticUnlock && !plan.residentMode) {
        static_cast<void>([_bridge recordLastResult:@"startup_disabled"]);
        [self stopApplicationWithCode:0];
        return;
    }
    if (plan.residentMode) {
        [self showResidentSurface];
    } else {
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    }
    if (!plan.automaticUnlock) {
        return;
    }

    const NSInteger seconds = std::clamp<NSInteger>(
        snapshot.loginDelaySeconds, 0, 600);
    const BOOL exitWhenComplete = plan.exitAfterUnlock ? YES : NO;
    __weak OPASwiftUIApplicationDelegate* weakSelf = self;
    dispatch_after(
        dispatch_time(
            DISPATCH_TIME_NOW,
            static_cast<int64_t>(seconds) *
                static_cast<int64_t>(NSEC_PER_SEC)),
        dispatch_get_main_queue(), ^{
            OPASwiftUIApplicationDelegate* strongSelf = weakSelf;
            if (strongSelf == nil || strongSelf->_shutdownStarted) {
                return;
            }
            if (![strongSelf->_bridge
                    startLoginUnlockAndExitWhenComplete:exitWhenComplete]) {
                static_cast<void>([strongSelf->_bridge
                    recordLastResult:@"fatal_Internal"]);
                ShowBackgroundNotification(
                    OPA_LOCALIZED(@"自动解锁失败"),
                    OPA_LOCALIZED(@"无法启动登录后解锁操作。"));
                if (exitWhenComplete) {
                    [strongSelf stopApplicationWithCode:70];
                }
            }
            [strongSelf updateResidentSurface];
        });
}

- (void)stopApplicationWithCode:(const int)code {
    if (_shutdownStarted) {
        return;
    }
    _exitCode = code;
    _exitConfirmed = YES;
    [NSApp terminate:self];
}

- (void)completeUninstallPreparation {
    if (_shutdownStarted) {
        return;
    }
    [_bridge openApplicationsFolder];
    [self stopApplicationWithCode:0];
}

- (void)beginApplicationShutdown {
    if (_shutdownStarted) {
        return;
    }
    _shutdownStarted = YES;
    [_window orderOut:nil];
    if (_residentSurface != nullptr) {
        _residentSurface->hide();
    }
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];

    const auto deadline = std::make_shared<std::atomic_bool>(false);
    _shutdownDeadline = deadline;
    const int forcedExitCode = _exitCode;
    OPAFrontendBridge* bridge = _bridge;
    const std::function<void()> recordShutdownTimeout = [bridge] {
        [bridge recordShutdownTimeout];
    };
    const dispatch_time_t statusAttemptDeadline = dispatch_time(
        DISPATCH_TIME_NOW,
        static_cast<int64_t>(2 * NSEC_PER_SEC - 10 * NSEC_PER_MSEC));
    const dispatch_time_t shutdownDeadline =
        dispatch_time(DISPATCH_TIME_NOW, 2 * NSEC_PER_SEC);
    dispatch_after(
        statusAttemptDeadline,
        dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            if (!deadline->load(std::memory_order_acquire)) {
                recordShutdownTimeout();
            }
        });
    dispatch_after(
        shutdownDeadline,
        dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE, 0), ^{
            if (!deadline->exchange(true, std::memory_order_acq_rel)) {
                std::_Exit(forcedExitCode);
            }
        });

    __weak OPASwiftUIApplicationDelegate* weakSelf = self;
    [_bridge shutdown:^{
        OPASwiftUIApplicationDelegate* strongSelf = weakSelf;
        if (strongSelf == nil ||
            strongSelf->_shutdownDeadline != deadline ||
            deadline->exchange(true, std::memory_order_acq_rel)) {
            return;
        }
        strongSelf->_shutdownDrained = YES;
        if (strongSelf->_terminationReplyPending) {
            strongSelf->_terminationReplyPending = NO;
            [NSApp replyToApplicationShouldTerminate:YES];
        } else {
            [NSApp terminate:strongSelf];
        }
    }];
}

- (void)createApplicationMenu {
    NSMenu* mainMenu = [[NSMenu alloc] initWithTitle:@""];
    NSMenuItem* appRoot = [[NSMenuItem alloc] initWithTitle:@""
                                                     action:nil
                                              keyEquivalent:@""];
    [mainMenu addItem:appRoot];
    NSMenu* appMenu = [[NSMenu alloc]
        initWithTitle:OPA_LOCALIZED(@"Vault Auto Unlock")];
    NSMenuItem* about = [appMenu
        addItemWithTitle:OPA_LOCALIZED(@"关于 Vault Auto Unlock")
                  action:@selector(showAboutPanel:)
           keyEquivalent:@""];
    about.target = self;
    [appMenu addItem:NSMenuItem.separatorItem];
    NSMenuItem* quit = [appMenu
        addItemWithTitle:OPA_LOCALIZED(@"退出 Vault Auto Unlock")
                  action:@selector(terminate:)
           keyEquivalent:@"q"];
    quit.target = NSApp;
    appRoot.submenu = appMenu;

    NSMenuItem* windowRoot = [[NSMenuItem alloc] initWithTitle:OPA_LOCALIZED(@"窗口")
                                                        action:nil
                                                 keyEquivalent:@""];
    [mainMenu addItem:windowRoot];
    NSMenu* windowMenu = [[NSMenu alloc] initWithTitle:OPA_LOCALIZED(@"窗口")];
    NSMenuItem* minimize = [windowMenu addItemWithTitle:OPA_LOCALIZED(@"最小化")
                                                 action:@selector(performMiniaturize:)
                                          keyEquivalent:@"m"];
    minimize.target = nil;
    NSMenuItem* close = [windowMenu addItemWithTitle:OPA_LOCALIZED(@"关闭窗口")
                                              action:@selector(performClose:)
                                       keyEquivalent:@"w"];
    close.target = nil;
    windowRoot.submenu = windowMenu;
    NSApp.windowsMenu = windowMenu;
    NSApp.mainMenu = mainMenu;
}

- (void)ensureWindow {
    if (_window != nil) {
        return;
    }
    const NSRect frame = NSMakeRect(0, 0, 960, 680);
    _window = [[NSWindow alloc]
        initWithContentRect:frame
                  styleMask:NSWindowStyleMaskTitled |
                            NSWindowStyleMaskClosable |
                            NSWindowStyleMaskMiniaturizable |
                            NSWindowStyleMaskResizable
                    backing:NSBackingStoreBuffered
                      defer:NO];
    _window.title = OPA_LOCALIZED(@"Vault Auto Unlock");
    _window.minSize = NSMakeSize(760, 520);
    _window.delegate = self;
    _window.tabbingMode = NSWindowTabbingModeDisallowed;
    _window.contentViewController =
        [OPAFrontendHostingFactory
            makeViewControllerWithBridge:_bridge
                           focusPassword:_options.focusPassword];
    [_window center];
}

- (void)showAboutPanel:(id)sender {
    static_cast<void>(sender);
    OPAFrontendSnapshot* snapshot = [_bridge snapshot];
    NSDictionary<NSAboutPanelOptionKey, id>* options = @{
        NSAboutPanelOptionApplicationName:
            OPA_LOCALIZED(@"Vault Auto Unlock"),
        NSAboutPanelOptionApplicationVersion: snapshot.displayVersion,
        NSAboutPanelOptionVersion: @"",
        NSAboutPanelOptionCredits: [[NSAttributedString alloc]
            initWithString:OPA_LOCALIZED(
                @"独立的非官方开源工具，与 1Password 或 AgileBits 无隶属、赞助或认可关系。")]
    };
    [NSApp orderFrontStandardAboutPanelWithOptions:options];
}

- (void)showManagementWindow:(id)sender {
    static_cast<void>(sender);
    if (_shutdownStarted) {
        return;
    }
    [self ensureWindow];
    [_window makeKeyAndOrderFront:nil];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyRegular];
    [NSApp activateIgnoringOtherApps:YES];
}

- (void)showResidentSurface {
    if (_shutdownStarted || _residentSurface == nullptr) {
        return;
    }
    [_window orderOut:nil];
    [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
    _residentSurface->show();
    [self updateResidentSurface];
}

- (void)updateResidentSurface {
    if (_residentSurface == nullptr || !_residentSurface->visible()) {
        return;
    }
    OPAFrontendSnapshot* snapshot = [_bridge snapshot];
    opa::macos::ResidentSurfacePresentation presentation;
    presentation.unlockEnabled = snapshot.settingsUsable &&
        snapshot.savedCredentialPresent &&
        snapshot.plaintextRiskAcknowledged && !snapshot.unlockRunning &&
        !snapshot.probeRunning;
    presentation.lastResult = ToUtf8(snapshot.lastResult);
    _residentSurface->update(presentation);
}

- (void)showFromExternalRequest:(NSNotification*)notification {
    if ([notification.userInfo[kFocusPasswordKey] boolValue]) {
        _options.focusPassword = true;
        [_bridge requestPasswordFocus];
    }
    [self showManagementWindow:nil];
}

- (void)residentFromExternalRequest:(NSNotification*)notification {
    static_cast<void>(notification);
    [self showResidentSurface];
}

- (void)startupFromExternalRequest:(NSNotification*)notification {
    static_cast<void>(notification);
    [self beginStartupSequence];
}

- (void)userNotificationCenter:(UNUserNotificationCenter*)center
       willPresentNotification:(UNNotification*)notification
         withCompletionHandler:
             (void (^)(UNNotificationPresentationOptions options))completionHandler {
    static_cast<void>(center);
    static_cast<void>(notification);
    if (opa::macos::IsMacUiSmokeTestMode()) {
        completionHandler(UNNotificationPresentationOptionNone);
        return;
    }
    completionHandler(
        UNNotificationPresentationOptionBanner |
        UNNotificationPresentationOptionList);
}

@end

namespace opa::macos {

int RunManagementApplication(const ManagementWindowOptions& options) {
    @autoreleasepool {
        NSRunningApplication* existing = ExistingApplication();
        if (existing != nil) {
            NSString* name = options.startupMode
                ? kStartupNotification
                : (options.startHidden
                    ? kResidentNotification
                    : kShowNotification);
            NSDictionary* userInfo = options.focusPassword
                ? @{kFocusPasswordKey : @YES}
                : nil;
            [NSDistributedNotificationCenter.defaultCenter
                postNotificationName:name
                              object:RuntimeBundleIdentifier()
                            userInfo:userInfo
                  deliverImmediately:YES];
            if (!options.startHidden && !options.startupMode) {
                [existing activateWithOptions:NSApplicationActivateAllWindows];
            }
            return 0;
        }

        NSApplication* application = NSApplication.sharedApplication;
        OPASwiftUIApplicationDelegate* delegate =
            [[OPASwiftUIApplicationDelegate alloc] initWithOptions:options];
        [delegate installEventHandlers];
        application.delegate = delegate;
        [application run];
        return delegate.exitCode;
    }
}

}  // namespace opa::macos
