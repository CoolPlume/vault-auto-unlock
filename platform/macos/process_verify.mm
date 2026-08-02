#include "platform/macos/process_verify.h"

#import <AppKit/AppKit.h>
#import <Security/Security.h>

namespace opa::macos {
namespace {

NSString* const kExpectedBundleIdentifier = @"com.1password.1password";
CFStringRef const kExpectedRequirement = CFSTR(
    "anchor apple generic and identifier \"com.1password.1password\" "
    "and certificate leaf[subject.OU] = \"2BUA8C4S2C\"");

class ScopedCF final {
public:
    ScopedCF() noexcept = default;
    explicit ScopedCF(CFTypeRef value) noexcept : value_(value) {}
    ScopedCF(const ScopedCF&) = delete;
    ScopedCF& operator=(const ScopedCF&) = delete;
    ~ScopedCF() {
        if (value_ != nullptr) {
            CFRelease(value_);
        }
    }
    [[nodiscard]] CFTypeRef get() const noexcept { return value_; }
private:
    CFTypeRef value_ = nullptr;
};

[[nodiscard]] bool HasExpectedSignature(pid_t process_id) {
    NSDictionary* attributes = @{
        (__bridge id)kSecGuestAttributePid : @(process_id)
    };

    SecCodeRef raw_code = nullptr;
    if (SecCodeCopyGuestWithAttributes(
            nullptr,
            (__bridge CFDictionaryRef)attributes,
            kSecCSDefaultFlags,
            &raw_code) != errSecSuccess ||
        raw_code == nullptr) {
        return false;
    }
    ScopedCF code(raw_code);

    SecRequirementRef raw_requirement = nullptr;
    if (SecRequirementCreateWithString(
            kExpectedRequirement,
            kSecCSDefaultFlags,
            &raw_requirement) != errSecSuccess ||
        raw_requirement == nullptr) {
        return false;
    }
    ScopedCF requirement(raw_requirement);

    return SecCodeCheckValidity(
               reinterpret_cast<SecCodeRef>(
                   const_cast<void*>(code.get())),
               kSecCSDefaultFlags,
               reinterpret_cast<SecRequirementRef>(
                   const_cast<void*>(requirement.get()))) ==
           errSecSuccess;
}

}  // namespace

std::vector<VerifiedProcess> GetVerifiedProcesses() {
    std::vector<VerifiedProcess> result;

    for (NSRunningApplication* application in
         NSWorkspace.sharedWorkspace.runningApplications) {
        if (application.terminated || application.processIdentifier <= 0) {
            continue;
        }
        if (![application.bundleIdentifier
                isEqualToString:kExpectedBundleIdentifier]) {
            continue;
        }
        if (!HasExpectedSignature(application.processIdentifier)) {
            continue;
        }

        NSString* executable_path = application.executableURL.path;
        if (executable_path.length == 0) {
            continue;
        }

        VerifiedProcess verified;
        verified.processId = application.processIdentifier;
        const char* executable_utf8 = executable_path.UTF8String;
        verified.executablePath =
            executable_utf8 != nullptr ? executable_utf8 : "";
        result.push_back(std::move(verified));
    }
    return result;
}

}  // namespace opa::macos
