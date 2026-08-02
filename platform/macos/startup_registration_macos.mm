#include "platform/macos/startup_registration_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#import <Foundation/Foundation.h>
#import <ServiceManagement/ServiceManagement.h>

#include <string>

namespace opa::macos {
namespace {

NSString* const kCanonicalBundlePath =
    @"/Applications/Vault Auto Unlock.app";
NSString* const kCanonicalBundleIdentifier =
    @"com.ziruo.vaultautounlock";

[[nodiscard]] std::string ErrorDescription(NSError* error) {
    if (error == nullptr || error.localizedDescription == nullptr) {
        return {};
    }
    const char* text = error.localizedDescription.UTF8String;
    return text != nullptr ? std::string(text) : std::string{};
}

[[nodiscard]] opa::application::StartupState StartupStateForStatus(
    const bool desired,
    const SMAppServiceStatus status) {
    const bool enabled = status == SMAppServiceStatusEnabled;
    const bool registered =
        enabled || status == SMAppServiceStatusRequiresApproval;
    opa::application::StartupState state;
    state.desired = desired;
    state.present = registered;
    state.matches = desired
        ? enabled
        : status == SMAppServiceStatusNotRegistered ||
            status == SMAppServiceStatusNotFound;
    switch (status) {
        case SMAppServiceStatusNotRegistered:
            state.diagnostic = "not_registered";
            break;
        case SMAppServiceStatusEnabled:
            state.diagnostic = "enabled";
            break;
        case SMAppServiceStatusRequiresApproval:
            state.diagnostic = "requires_approval";
            break;
        case SMAppServiceStatusNotFound:
            state.diagnostic = "not_found";
            break;
    }
    return state;
}

[[nodiscard]] bool IsCanonicalInstalledApplication() {
    NSBundle* bundle = NSBundle.mainBundle;
    NSString* path =
        bundle.bundleURL.path.stringByStandardizingPath;
    return [bundle.bundleIdentifier
               isEqualToString:kCanonicalBundleIdentifier] &&
           [path isEqualToString:kCanonicalBundlePath];
}

}  // namespace

std::expected<opa::application::StartupState, application::Error>
MacStartupRegistration::inspect(const bool desired) {
    if (IsMacUiSmokeTestMode()) {
        return opa::application::StartupState{
            desired, desired, true, "ui_smoke_isolated"};
    }
    @autoreleasepool {
        SMAppService* service = SMAppService.mainAppService;
        if (service == nullptr) {
            return std::unexpected(application::Error{
                application::ErrorCode::StartupRegistration,
                "main_app_service"});
        }
        return StartupStateForStatus(desired, service.status);
    }
}

std::expected<opa::application::StartupState, application::Error>
MacStartupRegistration::apply(const bool desired) {
    if (IsMacUiSmokeTestMode()) {
        return opa::application::StartupState{
            desired, desired, true, "ui_smoke_isolated"};
    }
    @autoreleasepool {
        if (!IsCanonicalInstalledApplication()) {
            return std::unexpected(application::Error{
                application::ErrorCode::StartupRegistration,
                "canonical_bundle_required"});
        }
        auto current = inspect(desired);
        if (!current) {
            return current;
        }
        if (current->matches ||
            (desired &&
             current->diagnostic == "requires_approval")) {
            return current;
        }

        SMAppService* service = SMAppService.mainAppService;
        NSError* error = nullptr;
        const BOOL succeeded = desired
            ? [service registerAndReturnError:&error]
            : [service unregisterAndReturnError:&error];
        if (!succeeded) {
            return std::unexpected(application::Error{
                application::ErrorCode::StartupRegistration,
                ErrorDescription(error),
                error != nullptr
                    ? static_cast<int>(error.code)
                    : 0});
        }
        return inspect(desired);
    }
}

void MacStartupRegistration::openSystemSettings() {
    if (IsMacUiSmokeTestMode()) {
        return;
    }
    @autoreleasepool {
        [SMAppService openSystemSettingsLoginItems];
    }
}

}  // namespace opa::macos
