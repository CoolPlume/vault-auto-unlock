#include "platform/macos/resident_surface_macos.h"

#import "app/macos/SwiftUI/OPALocalization.h"

#import <AppKit/AppKit.h>

#include <utility>

namespace
{

NSString* const kAppName = OPA_LOCALIZED(@"Vault Auto Unlock");
NSString* const kOpenManagementWindow = OPA_LOCALIZED(@"打开管理窗口");
NSString* const kUnlockNow = OPA_LOCALIZED(@"立即尝试解锁");
NSString* const kLastResult = OPA_LOCALIZED(@"最近结果：%@");
NSString* const kNoLastResult = OPA_LOCALIZED(@"暂无");
NSString* const kDirectQuit = OPA_LOCALIZED(@"退出 Vault Auto Unlock");

[[nodiscard]] NSString* FromUtf8(const std::string& value)
{
    NSString* converted = [[NSString alloc] initWithBytes:value.data()
                                                   length:value.size()
                                                 encoding:NSUTF8StringEncoding];
    return converted != nil ? converted : @"";
}

struct CallbackLifetime final
{
    explicit CallbackLifetime(opa::macos::ResidentSurfaceActions value)
        : actions(std::move(value))
    {
    }

    opa::macos::ResidentSurfaceActions actions;
};

} // namespace

@interface OPAResidentSurfaceTarget : NSObject <NSMenuDelegate>
{
    std::weak_ptr<CallbackLifetime> _lifetime;
}

- (instancetype)initWithLifetime:(std::weak_ptr<CallbackLifetime>)lifetime;
- (void)openManagementWindow:(id)sender;
- (void)unlockNow:(id)sender;
- (void)directQuit:(id)sender;

@end

@implementation OPAResidentSurfaceTarget

- (instancetype)initWithLifetime:(std::weak_ptr<CallbackLifetime>)lifetime
{
    self = [super init];
    if (self != nil)
    {
        _lifetime = std::move(lifetime);
    }
    return self;
}

- (void)menuWillOpen:(NSMenu*)menu
{
    static_cast<void>(menu);
    if (const auto lifetime = _lifetime.lock(); lifetime && lifetime->actions.refresh)
    {
        lifetime->actions.refresh();
    }
}

- (void)openManagementWindow:(id)sender
{
    static_cast<void>(sender);
    if (const auto lifetime = _lifetime.lock();
        lifetime && lifetime->actions.openManagementWindow)
    {
        lifetime->actions.openManagementWindow();
    }
}

- (void)unlockNow:(id)sender
{
    static_cast<void>(sender);
    if (const auto lifetime = _lifetime.lock(); lifetime && lifetime->actions.unlockNow)
    {
        lifetime->actions.unlockNow();
    }
}

- (void)directQuit:(id)sender
{
    static_cast<void>(sender);
    if (const auto lifetime = _lifetime.lock();
        lifetime && lifetime->actions.directQuit)
    {
        lifetime->actions.directQuit();
    }
}

@end

namespace opa::macos
{

struct MacResidentSurface::Impl final
{
    explicit Impl(ResidentSurfaceActions actions)
        : lifetime(std::make_shared<CallbackLifetime>(std::move(actions))),
          target([[OPAResidentSurfaceTarget alloc] initWithLifetime:lifetime])
    {
    }

    std::shared_ptr<CallbackLifetime> lifetime;
    OPAResidentSurfaceTarget* target;
    NSStatusItem* statusItem = nil;
    NSMenuItem* unlockItem = nil;
    NSMenuItem* lastResultItem = nil;
};

MacResidentSurface::MacResidentSurface(ResidentSurfaceActions actions)
    : impl_(std::make_unique<Impl>(std::move(actions)))
{
}

MacResidentSurface::~MacResidentSurface()
{
    hide();
    if (impl_)
    {
        impl_->lifetime.reset();
    }
}

MacResidentSurface::MacResidentSurface(MacResidentSurface&& other) noexcept = default;

MacResidentSurface& MacResidentSurface::operator=(MacResidentSurface&& other) noexcept
{
    if (this != &other)
    {
        hide();
        impl_ = std::move(other.impl_);
    }
    return *this;
}

void MacResidentSurface::show()
{
    if (!impl_ || impl_->statusItem != nil)
    {
        return;
    }

    impl_->statusItem =
        [NSStatusBar.systemStatusBar statusItemWithLength:NSSquareStatusItemLength];
    NSStatusBarButton* button = impl_->statusItem.button;
    button.image = [NSImage imageWithSystemSymbolName:@"arrow.triangle.2.circlepath"
                             accessibilityDescription:kAppName];
    button.toolTip = kAppName;

    NSMenu* menu = [[NSMenu alloc] initWithTitle:kAppName];
    menu.autoenablesItems = NO;
    menu.delegate = impl_->target;
    NSMenuItem* open = [menu addItemWithTitle:kOpenManagementWindow
                                       action:@selector(openManagementWindow:)
                                keyEquivalent:@""];
    open.target = impl_->target;
    open.image = [NSImage imageWithSystemSymbolName:@"macwindow"
                           accessibilityDescription:kOpenManagementWindow];
    open.enabled = impl_->lifetime->actions.openManagementWindow != nullptr;

    impl_->unlockItem = [menu addItemWithTitle:kUnlockNow
                                        action:@selector(unlockNow:)
                                 keyEquivalent:@""];
    impl_->unlockItem.target = impl_->target;
    impl_->unlockItem.image =
        [NSImage imageWithSystemSymbolName:@"arrow.triangle.2.circlepath"
                  accessibilityDescription:kUnlockNow];

    [menu addItem:NSMenuItem.separatorItem];
    impl_->lastResultItem =
        [menu addItemWithTitle:[NSString stringWithFormat:kLastResult, kNoLastResult]
                        action:nil
                 keyEquivalent:@""];
    impl_->lastResultItem.enabled = NO;
    [menu addItem:NSMenuItem.separatorItem];

    NSMenuItem* quit = [menu addItemWithTitle:kDirectQuit
                                       action:@selector(directQuit:)
                                keyEquivalent:@""];
    quit.target = impl_->target;
    quit.image = [NSImage imageWithSystemSymbolName:@"power"
                           accessibilityDescription:kDirectQuit];
    quit.enabled = impl_->lifetime->actions.directQuit != nullptr;
    impl_->statusItem.menu = menu;

    const std::shared_ptr<CallbackLifetime> lifetime = impl_->lifetime;
    const std::function<void()> refresh = lifetime->actions.refresh;
    if (refresh)
    {
        refresh();
    }
}

void MacResidentSurface::update(const ResidentSurfacePresentation& presentation)
{
    if (!impl_ || impl_->statusItem == nil)
    {
        return;
    }
    impl_->unlockItem.enabled =
        presentation.unlockEnabled && impl_->lifetime->actions.unlockNow != nullptr;
    NSString* lastResult = presentation.lastResult.empty()
                               ? kNoLastResult
                               : FromUtf8(presentation.lastResult);
    impl_->lastResultItem.title = [NSString stringWithFormat:kLastResult, lastResult];
}

void MacResidentSurface::hide() noexcept
{
    if (!impl_ || impl_->statusItem == nil)
    {
        return;
    }
    [NSStatusBar.systemStatusBar removeStatusItem:impl_->statusItem];
    impl_->statusItem = nil;
    impl_->unlockItem = nil;
    impl_->lastResultItem = nil;
}

bool MacResidentSurface::visible() const noexcept
{
    return impl_ && impl_->statusItem != nil;
}

} // namespace opa::macos
