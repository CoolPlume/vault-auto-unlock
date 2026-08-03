#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

typedef NS_ENUM(NSInteger, OPAFrontendDestination) {
    OPAFrontendDestinationOverview = 0,
    OPAFrontendDestinationAutomaticUnlock = 1,
    OPAFrontendDestinationResidentMode = 2,
    OPAFrontendDestinationDiagnostics = 3,
};

typedef NS_ENUM(NSInteger, OPAFrontendDraftPhase) {
    OPAFrontendDraftPhaseClean = 0,
    OPAFrontendDraftPhaseDirty = 1,
    OPAFrontendDraftPhaseInvalid = 2,
    OPAFrontendDraftPhaseSaving = 3,
    OPAFrontendDraftPhaseSaved = 4,
};

typedef NS_ENUM(NSInteger, OPAFrontendClosePreference) {
    OPAFrontendClosePreferenceAsk = 0,
    OPAFrontendClosePreferenceExit = 1,
    OPAFrontendClosePreferenceResident = 2,
};

typedef NS_ENUM(NSInteger, OPAFrontendCloseDisposition) {
    OPAFrontendCloseDispositionAsk = 0,
    OPAFrontendCloseDispositionExit = 1,
    OPAFrontendCloseDispositionResident = 2,
};

/// Immutable renderable state. Credential material is intentionally absent.
@interface OPAFrontendSnapshot : NSObject <NSCopying>

@property(nonatomic, assign) OPAFrontendDestination destination;
@property(nonatomic, assign) OPAFrontendDraftPhase draftPhase;
@property(nonatomic, assign) OPAFrontendClosePreference closePreference;

@property(nonatomic, copy) NSString *overviewTitle;
@property(nonatomic, copy) NSString *overviewDetail;
@property(nonatomic, copy) NSString *currentStateTitle;
@property(nonatomic, copy) NSString *lastResult;
@property(nonatomic, copy) NSString *lastError;
@property(nonatomic, copy) NSString *startupDiagnostic;
@property(nonatomic, copy) NSString *displayVersion;

@property(nonatomic, assign) BOOL settingsExist;
@property(nonatomic, assign) BOOL settingsUsable;
@property(nonatomic, assign) BOOL savedCredentialPresent;
@property(nonatomic, assign) BOOL dirty;
@property(nonatomic, assign) BOOL draftValid;
@property(nonatomic, assign) BOOL startupInspected;
@property(nonatomic, assign) BOOL startupAvailable;
@property(nonatomic, assign) BOOL startupDesired;
@property(nonatomic, assign) BOOL startupPresent;
@property(nonatomic, assign) BOOL startupMatches;
@property(nonatomic, assign) BOOL accessibilityGranted;
@property(nonatomic, assign) BOOL accessibilityRecoveryRequired;
@property(nonatomic, assign) BOOL accessibilityFirstAuthorizationRequired;
@property(nonatomic, assign) BOOL probeRunning;
@property(nonatomic, assign) BOOL unlockRunning;
@property(nonatomic, assign) BOOL unlockCancelling;
@property(nonatomic, assign) BOOL compatibilityAdvisoryVisible;
@property(nonatomic, assign) BOOL uiSmokeTestMode;
@property(nonatomic, assign) BOOL plaintextRiskAcknowledged;

@property(nonatomic, assign) BOOL loginUnlock;
@property(nonatomic, assign) BOOL residentStartup;
@property(nonatomic, assign) NSInteger loginDelaySeconds;
@property(nonatomic, assign) NSInteger unlockTimeoutSeconds;

@end

@interface OPAFrontendUninstallResult : NSObject

@property(nonatomic, assign) BOOL succeeded;
@property(nonatomic, assign) NSUInteger removedKnownFileCount;
@property(nonatomic, assign) NSUInteger retainedKnownFileCount;
@property(nonatomic, assign) NSUInteger unknownEntryCount;
@property(nonatomic, copy) NSString *summary;

@end

typedef void (^OPAFrontendStateDidChangeHandler)(OPAFrontendSnapshot *snapshot);
typedef void (^OPAFrontendShutdownCompletion)(void);
typedef void (^OPAFrontendPasswordFocusHandler)(void);
typedef void (^OPAFrontendUninstallDidCompleteHandler)(void);
typedef void (^OPAFrontendUnlockDidCompleteHandler)(
    BOOL succeeded,
    NSInteger exitCode,
    BOOL loginStartup,
    BOOL residentSurface,
    BOOL exitWhenComplete,
    NSString *message);

/// Thin Objective-C++ translation boundary for the in-process C++ backend.
/// It never retains a password and never exposes one through the snapshot.
@interface OPAFrontendBridge : NSObject

@property(nonatomic, copy, nullable) OPAFrontendStateDidChangeHandler stateDidChange;
@property(nonatomic, copy, nullable) OPAFrontendPasswordFocusHandler passwordFocusRequested;
@property(nonatomic, copy, nullable) OPAFrontendUninstallDidCompleteHandler uninstallDidComplete;
@property(nonatomic, copy, nullable) OPAFrontendUnlockDidCompleteHandler unlockDidComplete;

- (instancetype)initWithFocusPassword:(BOOL)focusPassword;

- (OPAFrontendSnapshot *)snapshot;
- (void)load;
- (void)refresh;
- (void)selectDestination:(OPAFrontendDestination)destination;
- (void)startProbe;
- (void)startUnlock;
- (void)startResidentUnlock;
- (BOOL)startLoginUnlockAndExitWhenComplete:(BOOL)exitWhenComplete;
- (void)cancelUnlock;
- (void)updateDraftWithPassword:(NSString *)password
           passwordConfirmation:(NSString *)passwordConfirmation
              replaceCredential:(BOOL)replaceCredential
                    loginUnlock:(BOOL)loginUnlock
                residentStartup:(BOOL)residentStartup
              loginDelaySeconds:(NSInteger)loginDelaySeconds
           unlockTimeoutSeconds:(NSInteger)unlockTimeoutSeconds
                closePreference:(OPAFrontendClosePreference)closePreference;
- (BOOL)saveDraft;
- (void)discardDraft;
- (void)saveWithPassword:(NSString *)password
       replaceCredential:(BOOL)replaceCredential
             loginUnlock:(BOOL)loginUnlock
         residentStartup:(BOOL)residentStartup
       loginDelaySeconds:(NSInteger)loginDelaySeconds
    unlockTimeoutSeconds:(NSInteger)unlockTimeoutSeconds
         closePreference:(OPAFrontendClosePreference)closePreference;
- (void)clearCredential;
- (void)resetSettings;
- (void)repairStartup;
- (BOOL)acknowledgePlaintextRisk;
- (OPAFrontendUninstallResult *)prepareUninstallRetainingData:(BOOL)retainData;
- (void)requestAccessibilityAuthorization;
- (void)openAccessibilitySettings;
- (void)openStartupSettings;
- (void)openApplicationsFolder;
- (void)requestPasswordFocus;
- (BOOL)recordLastResult:(NSString *)value;
- (OPAFrontendCloseDisposition)decideCloseForDirectQuit:(BOOL)directQuit
                                      selectedPreference:(OPAFrontendClosePreference)selectedPreference
                                            hasSelection:(BOOL)hasSelection
                                       rememberSelection:(BOOL)rememberSelection;
- (void)shutdown:(nullable OPAFrontendShutdownCompletion)completion;
- (void)recordShutdownTimeout;

@end

NS_ASSUME_NONNULL_END
