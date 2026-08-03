#include "application/application_core.h"
#include "application/capabilities.h"
#include "application/error.h"
#include "application/lifecycle/application_lifecycle.h"
#include "application/lifecycle/uninstall_preparation.h"
#include "application/settings/settings_codec.h"
#include "application/unlock_service.h"
#include "application/update/stable_update_provider.h"
#include "domain/settings.h"
#include "domain/unlock_state.h"
#include "entrypoints/cli/cli_contract.h"
#include "management/management_session.h"
#include "management/presentation_model.h"

#include <chrono>
#include <expected>
#include <iostream>
#include <memory>
#include <optional>
#include <stop_token>
#include <string>
#include <utility>
#include <variant>
#include <vector>

namespace {

using namespace std::chrono_literals;

int failures = 0;

void Check(
    const bool condition,
    const char* expression,
    const int line) {
    if (condition) {
        return;
    }
    std::cerr
        << "FAILED line " << line << ": " << expression << '\n';
    ++failures;
}

#define CHECK(expression) Check((expression), #expression, __LINE__)

class FakeClock final : public opa::application::MonotonicClock {
public:
    [[nodiscard]] time_point now() const noexcept override {
        return now_;
    }

    [[nodiscard]] bool waitFor(
        const std::chrono::milliseconds duration,
        const std::stop_token stopToken) override {
        if (stopToken.stop_requested()) {
            return false;
        }
        now_ += duration;
        return true;
    }

private:
    time_point now_{};
};

class FakeLease final : public opa::application::OperationLease {};

class FakeGate final : public opa::application::OperationGate {
public:
    bool available = true;

    [[nodiscard]] std::expected<opa::application::LeaseAttempt, opa::application::Error>
    tryAcquire() override {
        opa::application::LeaseAttempt attempt;
        if (available) {
            attempt.lease = std::make_unique<FakeLease>();
        }
        return attempt;
    }
};

class FakeUnlockPlatform final : public opa::application::UnlockPlatform {
public:
    std::vector<opa::domain::UnlockObservation> observations;
    bool submitted = false;
    int launchRequests = 0;
    int temporaryTargetPreparations = 0;
    int finishCalls = 0;

    [[nodiscard]] std::expected<
        opa::domain::UnlockObservation,
        opa::application::Error>
    observe(const std::stop_token stopToken) override {
        if (stopToken.stop_requested()) {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::Cancelled,
                {},
                0});
        }
        if (observations.empty()) {
            return opa::domain::UnlockObservation{};
        }
        const std::size_t selected =
            (std::min)(nextObservation, observations.size() - 1);
        ++nextObservation;
        return observations[selected];
    }

    void requestOnePasswordWindow() override {
        ++launchRequests;
    }

    void prepareTemporarilyUnavailableTarget() override {
        ++temporaryTargetPreparations;
    }

    void finishUnlockAttempt() noexcept override {
        ++finishCalls;
    }

    [[nodiscard]] std::expected<void, opa::application::Error>
    submitCredential(
        const std::string_view password,
        const std::stop_token stopToken) override {
        if (stopToken.stop_requested()) {
            return std::unexpected(
                opa::application::Error{
                    opa::application::ErrorCode::Cancelled,
                    {},
                    0});
        }
        submitted = password == "secret";
        if (!submitted) {
            return std::unexpected(
                opa::application::Error{
                    opa::application::ErrorCode::CredentialWrite,
                    {},
                    0});
        }
        return {};
    }

private:
    std::size_t nextObservation = 0;
};

class FakeSettingsStore final : public opa::application::SettingsStore {
public:
    opa::application::StoredSettings stored;
    int saves = 0;
    bool failSave = false;

    [[nodiscard]] std::expected<
        opa::application::StoredSettings,
        opa::application::Error>
    load() override {
        return stored;
    }

    [[nodiscard]] std::expected<void, opa::application::Error> save(
        const opa::domain::AppSettings& settings) override {
        if (failSave) {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::SettingsIo,
                "save_failed"});
        }
        stored = {settings, true};
        ++saves;
        return {};
    }
};

class FakeStartupRegistration final
    : public opa::application::StartupRegistration {
public:
    bool present = false;
    bool failInspect = false;
    bool failApply = false;
    int applies = 0;

    [[nodiscard]] std::expected<
        opa::application::StartupState,
        opa::application::Error>
    inspect(const bool desired) override {
        if (failInspect) {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::StartupRegistration,
                "inspect_failed"});
        }
        return opa::application::StartupState{
            desired,
            present,
            desired == present,
            {}};
    }

    [[nodiscard]] std::expected<
        opa::application::StartupState,
        opa::application::Error>
    apply(const bool desired) override {
        ++applies;
        if (failApply) {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::StartupRegistration,
                "apply_failed"});
        }
        present = desired;
        return inspect(desired);
    }
};

class FakeLastResultStore final
    : public opa::application::LastResultStore {
public:
    std::string value;
    bool failRead = false;
    bool failRecord = false;
    int records = 0;

    [[nodiscard]] std::expected<std::string, opa::application::Error>
    read() override {
        if (failRead) {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::StorageUnavailable,
                "read_last_result"});
        }
        return value;
    }

    [[nodiscard]] std::expected<void, opa::application::Error> record(
        const std::string_view result) override {
        if (failRecord) {
            return std::unexpected(opa::application::Error{
                opa::application::ErrorCode::StorageUnavailable,
                "write_last_result"});
        }
        value = result;
        ++records;
        return {};
    }
};

class FakeManagementOperationHost final
    : public opa::management::ManagementOperationHost {
public:
    void startProbe(
        ProbeTask task,
        ProbeCompletion completion) override {
        probeTask = std::move(task);
        probeCompletion = std::move(completion);
        probeStop = std::stop_source{};
    }

    void startUnlock(
        UnlockTask task,
        UnlockCompletion completion) override {
        unlockTask = std::move(task);
        unlockCompletion = std::move(completion);
        unlockStop = std::stop_source{};
    }

    void cancelUnlock() noexcept override {
        ++unlockCancellations;
        unlockStop.request_stop();
    }

    void cancelAll() noexcept override {
        ++allCancellations;
        probeStop.request_stop();
        unlockStop.request_stop();
    }

    void beginShutdown(
        ShutdownCompletion completion) noexcept override {
        ++shutdowns;
        cancelAll();
        shutdownCompletion = std::move(completion);
    }

    void completeShutdown() {
        CHECK(static_cast<bool>(shutdownCompletion));
        auto completion = std::move(shutdownCompletion);
        shutdownCompletion = {};
        completion();
    }

    void executeProbe() {
        CHECK(static_cast<bool>(probeTask));
        probeResult = probeTask(probeStop.get_token());
    }

    void deliverProbe() {
        CHECK(probeResult.has_value());
        ProbeCompletion completion = std::move(probeCompletion);
        auto result = std::move(*probeResult);
        probeTask = {};
        probeResult.reset();
        completion(std::move(result));
    }

    void executeUnlock() {
        CHECK(static_cast<bool>(unlockTask));
        unlockResult = unlockTask(unlockStop.get_token());
    }

    void deliverUnlock() {
        CHECK(unlockResult.has_value());
        UnlockCompletion completion = std::move(unlockCompletion);
        auto result = std::move(*unlockResult);
        unlockTask = {};
        unlockResult.reset();
        completion(std::move(result));
    }

    int unlockCancellations = 0;
    int allCancellations = 0;
    int shutdowns = 0;

private:
    ProbeTask probeTask;
    ProbeCompletion probeCompletion;
    UnlockTask unlockTask;
    UnlockCompletion unlockCompletion;
    std::function<void()> shutdownCompletion;
    std::stop_source probeStop;
    std::stop_source unlockStop;
    std::optional<opa::management::ProbeResult> probeResult;
    std::optional<opa::management::UnlockResult> unlockResult;
};

void TestSettingsCodec() {
    const auto defaults = opa::application::ParseSettings("");
    CHECK(defaults.has_value());
    CHECK(defaults->loginDelaySeconds == 20);
    CHECK(defaults->unlockTimeoutSeconds == 90);
    CHECK(
        defaults->sidebarPresentation.form ==
        opa::domain::SidebarForm::Expanded);
    CHECK(!defaults->sidebarPresentation.expandedWidth.has_value());

    opa::domain::AppSettings original;
    original.password = "  p=密码;#\\tab\t  ";
    original.loginUnlock = true;
    original.residentStartup = true;
    original.loginDelaySeconds = 41;
    original.unlockTimeoutSeconds = 120;
    original.closePreference = opa::domain::ClosePreference::Resident;
    original.window = {true, -120, 80, 1024, 768};
    original.sidebarPresentation = {
        opa::domain::SidebarForm::Compact,
        251};

    const auto text = opa::application::SerializeSettings(original);
    CHECK(text.has_value());
    CHECK(text->find("[Metadata]\r\nFormatVersion=1\r\n") == 0);
    CHECK(opa::application::SettingsFormatVersion(*text) == 1);
    const auto parsed = opa::application::ParseSettings(*text);
    CHECK(parsed.has_value());
    CHECK(*parsed == original);

    const std::string legacy =
        "[Credential]\r\nPassword=legacy-value\r\n";
    CHECK(opa::application::SettingsFormatVersion(legacy) == 0);
    CHECK(opa::application::ParseSettings(legacy).has_value());

    const std::string future =
        "[Metadata]\r\nFormatVersion=2\r\n\r\n"
        "[Credential]\r\nPassword=future-value\r\n";
    CHECK(opa::application::SettingsFormatVersion(future) == 2);
    const auto futureSettings = opa::application::ParseSettings(future);
    CHECK(!futureSettings.has_value());
    CHECK(
        futureSettings.error().code ==
        opa::domain::SettingsErrorCode::UnsupportedFormatVersion);

    const std::string invalidUtf8("\xc0\xaf", 2);
    opa::domain::AppSettings invalid;
    invalid.password = invalidUtf8;
    const auto validation = opa::domain::ValidateSettings(invalid);
    CHECK(!validation.has_value());
    CHECK(
        validation.error().code ==
        opa::domain::SettingsErrorCode::InvalidPassword);
}

void TestDraftValidation() {
    using opa::domain::AppSettings;
    using opa::domain::SettingsErrorCode;
    using opa::domain::SidebarForm;
    using opa::domain::ValidateDraft;
    using opa::domain::ValidateSettings;

    const auto defaults = ValidateDraft(AppSettings{});
    CHECK(defaults.valid);
    CHECK(defaults.passwordValid);
    CHECK(defaults.loginUnlockPasswordPresent);
    CHECK(defaults.loginDelayValid);
    CHECK(defaults.unlockTimeoutValid);
    CHECK(defaults.windowPlacementValid);
    CHECK(defaults.sidebarPresentationValid);
    CHECK(ValidateSettings(AppSettings{}).has_value());

    AppSettings multipleInvalid;
    multipleInvalid.password = "invalid\npassword";
    multipleInvalid.loginDelaySeconds = opa::domain::kMinimumLoginDelaySeconds - 1;
    multipleInvalid.unlockTimeoutSeconds =
        opa::domain::kMaximumUnlockTimeoutSeconds + 1;
    multipleInvalid.window = {true, 0, 0, 319, 239};
    multipleInvalid.sidebarPresentation = {
        static_cast<SidebarForm>(999),
        opa::domain::kSidebarMaximumExpandedWidth + 1};

    const auto multiple = ValidateDraft(multipleInvalid);
    CHECK(!multiple.valid);
    CHECK(!multiple.passwordValid);
    CHECK(multiple.loginUnlockPasswordPresent);
    CHECK(!multiple.loginDelayValid);
    CHECK(!multiple.unlockTimeoutValid);
    CHECK(!multiple.windowPlacementValid);
    CHECK(!multiple.sidebarPresentationValid);
    const auto firstError = ValidateSettings(multipleInvalid);
    CHECK(!firstError.has_value());
    CHECK(firstError.error().code == SettingsErrorCode::InvalidPassword);

    multipleInvalid.password = "valid-password";
    const auto loginDelayError = ValidateSettings(multipleInvalid);
    CHECK(!loginDelayError.has_value());
    CHECK(loginDelayError.error().code == SettingsErrorCode::InvalidLoginDelay);

    multipleInvalid.loginDelaySeconds = 20;
    const auto timeoutError = ValidateSettings(multipleInvalid);
    CHECK(!timeoutError.has_value());
    CHECK(timeoutError.error().code == SettingsErrorCode::InvalidUnlockTimeout);

    multipleInvalid.unlockTimeoutSeconds = 90;
    const auto windowError = ValidateSettings(multipleInvalid);
    CHECK(!windowError.has_value());
    CHECK(windowError.error().code == SettingsErrorCode::InvalidWindowPlacement);

    multipleInvalid.window = {};
    const auto sidebarError = ValidateSettings(multipleInvalid);
    CHECK(!sidebarError.has_value());
    CHECK(sidebarError.error().code == SettingsErrorCode::InvalidValue);

    AppSettings missingPassword;
    missingPassword.loginUnlock = true;
    const auto missing = ValidateDraft(missingPassword);
    CHECK(!missing.valid);
    CHECK(missing.passwordValid);
    CHECK(!missing.loginUnlockPasswordPresent);
    CHECK(missing.loginDelayValid);
    CHECK(missing.unlockTimeoutValid);
    CHECK(missing.windowPlacementValid);
    CHECK(missing.sidebarPresentationValid);
    const auto missingError = ValidateSettings(missingPassword);
    CHECK(!missingError.has_value());
    CHECK(
        missingError.error().code ==
        SettingsErrorCode::PasswordRequiredForLoginUnlock);
}

void TestSidebarSettingsCodec() {
    using opa::application::ParseSettings;
    using opa::application::SerializeSettings;
    using opa::domain::AppSettings;
    using opa::domain::ClosePreference;
    using opa::domain::SidebarForm;

    for (const SidebarForm form : {
             SidebarForm::Expanded,
             SidebarForm::Compact}) {
        for (const int width : {200, 251, 300}) {
            AppSettings source;
            source.password = "fictional-sidebar-codec-password";
            source.sidebarPresentation = {form, width};
            const auto serialized = SerializeSettings(source);
            CHECK(serialized.has_value());
            CHECK(
                serialized->find("SidebarForm=") ==
                serialized->rfind("SidebarForm="));
            CHECK(
                serialized->find("SidebarExpandedWidth=") ==
                serialized->rfind("SidebarExpandedWidth="));
            CHECK(
                serialized->find(
                    form == SidebarForm::Compact
                        ? "SidebarForm=compact"
                        : "SidebarForm=expanded") !=
                std::string::npos);
            const auto parsed = ParseSettings(*serialized);
            CHECK(parsed.has_value());
            CHECK(parsed->sidebarPresentation == source.sidebarPresentation);
        }
    }

    const std::string tolerant =
        "[Credential]\r\n"
        "Password=fictional-existing-password\r\n\r\n"
        "[Startup]\r\n"
        "LoginUnlock=true\r\n"
        "ResidentStartup=true\r\n"
        "DelaySeconds=44\r\n"
        "TimeoutSeconds=123\r\n\r\n"
        "[Window]\r\n"
        "ClosePreference=resident\r\n"
        "SidebarForm=unrecognized\r\n"
        "SidebarExpandedWidth=not-an-integer\r\n"
        "X=-20\r\n"
        "Y=40\r\n"
        "Width=960\r\n"
        "Height=680\r\n";
    const auto parsedTolerant = ParseSettings(tolerant);
    CHECK(parsedTolerant.has_value());
    CHECK(parsedTolerant->password == "fictional-existing-password");
    CHECK(parsedTolerant->loginUnlock);
    CHECK(parsedTolerant->residentStartup);
    CHECK(parsedTolerant->loginDelaySeconds == 44);
    CHECK(parsedTolerant->unlockTimeoutSeconds == 123);
    CHECK(parsedTolerant->closePreference == ClosePreference::Resident);
    CHECK(parsedTolerant->window.valid);
    CHECK(
        parsedTolerant->sidebarPresentation.form ==
        SidebarForm::Expanded);
    CHECK(
        !parsedTolerant->sidebarPresentation.expandedWidth.has_value());

    for (const std::string_view invalidWidth : {"199", "301"}) {
        const std::string text =
            "[Window]\r\nSidebarForm=compact\r\n"
            "SidebarExpandedWidth=" + std::string(invalidWidth) +
            "\r\n";
        const auto parsed = ParseSettings(text);
        CHECK(parsed.has_value());
        CHECK(
            parsed->sidebarPresentation.form == SidebarForm::Compact);
        CHECK(!parsed->sidebarPresentation.expandedWidth.has_value());
    }

    AppSettings invalid;
    invalid.sidebarPresentation.expandedWidth = 199;
    CHECK(!SerializeSettings(invalid).has_value());
    invalid.sidebarPresentation.expandedWidth.reset();
    invalid.sidebarPresentation.form =
        static_cast<SidebarForm>(999);
    CHECK(!SerializeSettings(invalid).has_value());
}

void TestSidebarPresentationResolver() {
    using opa::domain::NormalizeSidebarPresentationPreference;
    using opa::domain::ResolveSidebarPresentation;
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;

    const SidebarPresentationPreference expanded;
    for (const int width : {640, 799}) {
        const auto resolved =
            ResolveSidebarPresentation(expanded, width);
        CHECK(resolved.preference == expanded);
        CHECK(resolved.forcedCompact);
        CHECK(resolved.effectiveForm == SidebarForm::Compact);
        CHECK(resolved.effectiveExpandedWidth == 216);
        CHECK(resolved.effectiveWidth == 64);
    }
    for (const int width : {800, 1119}) {
        const auto resolved =
            ResolveSidebarPresentation(expanded, width);
        CHECK(!resolved.forcedCompact);
        CHECK(resolved.effectiveForm == SidebarForm::Expanded);
        CHECK(resolved.effectiveExpandedWidth == 216);
        CHECK(resolved.effectiveWidth == 216);
    }
    for (const int width : {1120, 1600}) {
        const auto resolved =
            ResolveSidebarPresentation(expanded, width);
        CHECK(!resolved.forcedCompact);
        CHECK(resolved.effectiveForm == SidebarForm::Expanded);
        CHECK(resolved.effectiveExpandedWidth == 240);
        CHECK(resolved.effectiveWidth == 240);
    }

    const SidebarPresentationPreference custom{
        SidebarForm::Expanded,
        287};
    const auto constrained = ResolveSidebarPresentation(custom, 700);
    const auto restored = ResolveSidebarPresentation(custom, 960);
    CHECK(constrained.preference == custom);
    CHECK(constrained.effectiveForm == SidebarForm::Compact);
    CHECK(constrained.effectiveExpandedWidth == 287);
    CHECK(restored.preference == custom);
    CHECK(restored.effectiveForm == SidebarForm::Expanded);
    CHECK(restored.effectiveExpandedWidth == 287);

    const SidebarPresentationPreference compact{
        SidebarForm::Compact,
        275};
    const auto compactResolved =
        ResolveSidebarPresentation(compact, 1200);
    CHECK(!compactResolved.forcedCompact);
    CHECK(compactResolved.effectiveForm == SidebarForm::Compact);
    CHECK(compactResolved.effectiveExpandedWidth == 275);
    CHECK(compactResolved.effectiveWidth == 64);
    const auto compactNarrow =
        ResolveSidebarPresentation(compact, 700);
    CHECK(!compactNarrow.forcedCompact);
    CHECK(compactNarrow.effectiveForm == SidebarForm::Compact);

    const SidebarPresentationPreference invalid{
        SidebarForm::Expanded,
        999};
    const auto normalized = ResolveSidebarPresentation(invalid, 1200);
    CHECK(!normalized.preference.expandedWidth.has_value());
    CHECK(normalized.effectiveExpandedWidth == 240);

    const auto fullyNormalized =
        NormalizeSidebarPresentationPreference({
            static_cast<SidebarForm>(999),
            199});
    CHECK(fullyNormalized.form == SidebarForm::Expanded);
    CHECK(!fullyNormalized.expandedWidth.has_value());
}

void TestUnlockAndConfirmation() {
    FakeUnlockPlatform platform;
    opa::domain::UnlockObservation locked;
    locked.state = opa::domain::CurrentState::Locked;
    locked.readiness = opa::domain::LockTargetReadiness::Ready;
    locked.diagnostics.rawPasswordElementCount = 1;
    locked.diagnostics.compatibleTargetCount = 1;
    opa::domain::UnlockObservation unlocked;
    unlocked.state = opa::domain::CurrentState::Unlocked;
    platform.observations = {locked, unlocked};
    FakeGate gate;
    FakeClock clock;
    opa::application::UnlockService service(platform, gate, clock);

    const auto outcome =
        service.unlock("secret", opa::application::UnlockPolicy{});
    CHECK(outcome.has_value());
    CHECK(*outcome == opa::domain::UnlockOutcome::Unlocked);
    CHECK(platform.submitted);
    CHECK(platform.finishCalls == 1);
}

void TestAmbiguityFailsAfterStableSamples() {
    FakeUnlockPlatform platform;
    opa::domain::UnlockObservation ambiguous;
    ambiguous.state = opa::domain::CurrentState::Indeterminate;
    ambiguous.indeterminateReason =
        opa::domain::IndeterminateReason::Ambiguous;
    ambiguous.diagnostics.rawPasswordElementCount = 2;
    platform.observations = {ambiguous};
    FakeGate gate;
    FakeClock clock;
    opa::application::UnlockService service(platform, gate, clock);

    const auto outcome =
        service.unlock("secret", opa::application::UnlockPolicy{});
    CHECK(!outcome.has_value());
    CHECK(
        outcome.error().code ==
        opa::application::ErrorCode::AmbiguousTargets);
}

void TestTemporarilyUnavailableTargetKeepsPolling() {
    FakeUnlockPlatform platform;
    opa::domain::UnlockObservation unavailable;
    unavailable.state = opa::domain::CurrentState::Locked;
    unavailable.readiness =
        opa::domain::LockTargetReadiness::TemporarilyUnavailable;
    unavailable.diagnostics.rawPasswordElementCount = 1;
    unavailable.diagnostics.supportedLockWindowCount = 1;
    opa::domain::UnlockObservation locked;
    locked.state = opa::domain::CurrentState::Locked;
    locked.readiness = opa::domain::LockTargetReadiness::Ready;
    locked.diagnostics.rawPasswordElementCount = 1;
    locked.diagnostics.compatibleTargetCount = 1;
    locked.diagnostics.supportedLockWindowCount = 1;
    opa::domain::UnlockObservation unlocked;
    unlocked.state = opa::domain::CurrentState::Unlocked;
    unlocked.diagnostics.knownUnlockedWindowCount = 1;
    platform.observations = {
        unavailable,
        unavailable,
        locked,
        unlocked};
    FakeGate gate;
    FakeClock clock;
    opa::application::UnlockService service(platform, gate, clock);

    const auto outcome =
        service.unlock("secret", opa::application::UnlockPolicy{});
    CHECK(outcome.has_value());
    CHECK(*outcome == opa::domain::UnlockOutcome::Unlocked);
    CHECK(platform.submitted);
    CHECK(platform.temporaryTargetPreparations == 1);
    CHECK(platform.finishCalls == 1);
}

void TestLaunchAndTimeout() {
    FakeUnlockPlatform platform;
    platform.observations = {opa::domain::UnlockObservation{}};
    FakeGate gate;
    FakeClock clock;
    opa::application::UnlockService service(platform, gate, clock);
    opa::application::UnlockPolicy policy;
    policy.timeout = 3s;

    const auto outcome = service.unlock("secret", policy);
    CHECK(!outcome.has_value());
    CHECK(
        outcome.error().code ==
        opa::application::ErrorCode::UnlockTimeout);
    CHECK(platform.launchRequests == 1);
    CHECK(platform.finishCalls == 1);
}

void TestAlreadyRunning() {
    FakeUnlockPlatform platform;
    FakeGate gate;
    gate.available = false;
    FakeClock clock;
    opa::application::UnlockService service(platform, gate, clock);

    const auto outcome =
        service.unlock("secret", opa::application::UnlockPolicy{});
    CHECK(outcome.has_value());
    CHECK(*outcome == opa::domain::UnlockOutcome::AlreadyRunning);
}

void TestApplicationCoreSaveAndApply() {
    FakeSettingsStore settings;
    FakeStartupRegistration startup;
    FakeUnlockPlatform platform;
    FakeGate gate;
    FakeClock clock;
    opa::application::ApplicationCore application(
        settings, startup, platform, gate, clock);

    opa::domain::AppSettings desired;
    desired.password = "secret";
    desired.plaintextRiskAcknowledged = true;
    desired.loginUnlock = true;
    const auto saved = application.saveAndApply(desired);
    CHECK(saved.has_value());
    CHECK(settings.saves == 1);
    CHECK(startup.applies == 1);
    CHECK(saved->startup.matches);

    const auto snapshot = application.loadSnapshot();
    CHECK(snapshot.has_value());
    CHECK(snapshot->settings == desired);
    CHECK(snapshot->startup.matches);

    desired.window = {true, 10, 20, 800, 600};
    const auto savedOnly = application.saveSettings(desired);
    CHECK(savedOnly.has_value());
    CHECK(settings.saves == 2);
    CHECK(startup.applies == 1);
}

void TestApplicationCoreRequiresPlaintextRiskAcknowledgement() {
    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "secret";
    FakeStartupRegistration startup;
    FakeUnlockPlatform platform;
    FakeGate gate;
    FakeClock clock;
    opa::application::ApplicationCore application(
        settings, startup, platform, gate, clock);

    const auto blocked = application.unlock();
    CHECK(!blocked.has_value());
    CHECK(
        blocked.error().code ==
        opa::application::ErrorCode::CredentialRiskAcknowledgementRequired);
    CHECK(!platform.submitted);
    CHECK(platform.finishCalls == 0);

    const auto blockedSave = application.saveSettings(settings.stored.value);
    CHECK(!blockedSave.has_value());
    CHECK(
        blockedSave.error().code ==
        opa::application::ErrorCode::CredentialRiskAcknowledgementRequired);
    CHECK(settings.saves == 0);

    auto loginWithoutCredential = opa::domain::AppSettings{};
    loginWithoutCredential.loginUnlock = true;
    const auto blockedLogin = application.saveAndApply(loginWithoutCredential);
    CHECK(!blockedLogin.has_value());
    CHECK(
        blockedLogin.error().code ==
        opa::application::ErrorCode::CredentialRiskAcknowledgementRequired);
    CHECK(settings.saves == 0);
    CHECK(startup.applies == 0);
}

void TestStableUpdateProviderShipsDisabled() {
    opa::application::DisabledStableUpdateProvider provider;
    const auto result = provider.check("1.0.0");
    CHECK(result.has_value());
    CHECK(result->status == opa::application::StableUpdateStatus::Disabled);
    CHECK(result->semanticVersion.empty());
    CHECK(result->publishDate.empty());
    CHECK(result->releasePageUri.empty());

    std::stop_source stop;
    stop.request_stop();
    const auto cancelled = provider.check("1.0.0", stop.get_token());
    CHECK(!cancelled.has_value());
    CHECK(cancelled.error().code == opa::application::ErrorCode::Cancelled);
}

void TestLastResultCapability() {
    using opa::application::IsValidLastResult;

    CHECK(IsValidLastResult("unlock_success"));
    CHECK(!IsValidLastResult(""));
    CHECK(!IsValidLastResult("contains whitespace"));
    CHECK(!IsValidLastResult("contains\ttab"));
    CHECK(!IsValidLastResult(std::string(1, '\x7f')));
    CHECK(!IsValidLastResult(std::string(257, 'x')));

    FakeSettingsStore settings;
    FakeStartupRegistration startup;
    FakeLastResultStore results;
    results.value = "already_unlocked";
    opa::application::ApplicationCore application(
        settings, startup, &results);

    const auto loaded = application.readLastResult();
    CHECK(loaded.has_value());
    CHECK(*loaded == "already_unlocked");

    const auto recorded =
        application.recordLastResult("settings_saved");
    CHECK(recorded.has_value());
    CHECK(results.value == "settings_saved");
    CHECK(results.records == 1);

    const auto invalid =
        application.recordLastResult("invalid\nresult");
    CHECK(!invalid.has_value());
    CHECK(results.value == "settings_saved");
    CHECK(results.records == 1);

    results.failRecord = true;
    const auto writeFailure =
        application.recordLastResult("startup_repaired");
    CHECK(!writeFailure.has_value());
    CHECK(
        writeFailure.error().code ==
        opa::application::ErrorCode::StorageUnavailable);

    results.failRead = true;
    const auto readFailure = application.readLastResult();
    CHECK(!readFailure.has_value());
    CHECK(
        readFailure.error().code ==
        opa::application::ErrorCode::StorageUnavailable);

    results.failRead = false;
    results.value = "invalid result";
    const auto invalidPersisted = application.readLastResult();
    CHECK(!invalidPersisted.has_value());
    CHECK(
        invalidPersisted.error().code ==
        opa::application::ErrorCode::StorageUnavailable);

    opa::application::ApplicationCore withoutResults(settings, startup);
    CHECK(!withoutResults.readLastResult().has_value());
    CHECK(!withoutResults.recordLastResult("settings_saved").has_value());
}

void TestProbeStatusCodes() {
    opa::domain::UnlockObservation observation;
    observation.state = opa::domain::CurrentState::NotRunning;
    CHECK(opa::cli::StatusCode(observation) == "probe_not_running");

    observation.state = opa::domain::CurrentState::Locked;
    observation.readiness = opa::domain::LockTargetReadiness::Ready;
    CHECK(opa::cli::StatusCode(observation) == "probe_locked");
    observation.readiness =
        opa::domain::LockTargetReadiness::TemporarilyUnavailable;
    CHECK(
        opa::cli::StatusCode(observation) ==
        "probe_locked_temporarily_unavailable");

    observation.state = opa::domain::CurrentState::Unlocked;
    CHECK(opa::cli::StatusCode(observation) == "probe_unlocked");
    observation.state = opa::domain::CurrentState::Unsupported;
    CHECK(opa::cli::StatusCode(observation) == "probe_unsupported");
    observation.state = opa::domain::CurrentState::Indeterminate;
    observation.indeterminateReason =
        opa::domain::IndeterminateReason::Ambiguous;
    CHECK(
        opa::cli::StatusCode(observation) ==
        "probe_indeterminate_ambiguous");
    observation.indeterminateReason =
        opa::domain::IndeterminateReason::Unclassified;
    CHECK(
        opa::cli::StatusCode(observation) ==
        "probe_indeterminate_unclassified");
}

void TestManagementSessionOwnsLastResultFlow() {
    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "fictional-saved-password";
    settings.stored.value.plaintextRiskAcknowledged = true;
    FakeStartupRegistration startup;
    FakeLastResultStore results;
    results.value = "already_unlocked";
    opa::management::ManagementSession session(
        settings, startup, &results);

    const auto loaded = session.loadLastResult();
    CHECK(loaded.has_value());
    CHECK(session.state().lastResult == "already_unlocked");
    CHECK(!session.state().lastResultError.has_value());

    results.failRead = true;
    const auto failedLoad = session.loadLastResult();
    CHECK(!failedLoad.has_value());
    CHECK(session.state().lastResult == "already_unlocked");
    CHECK(session.state().lastResultError.has_value());
    CHECK(
        session.state().lastResultError->code ==
        opa::application::ErrorCode::StorageUnavailable);
    results.failRead = false;
    CHECK(session.loadLastResult().has_value());
    CHECK(!session.state().lastResultError.has_value());

    opa::domain::UnlockObservation observation;
    observation.state = opa::domain::CurrentState::Locked;
    observation.readiness = opa::domain::LockTargetReadiness::Ready;
    const auto probe = session.beginProbe();
    CHECK(session.completeProbe(probe, observation));
    CHECK(results.value == "probe_locked");
    CHECK(session.state().lastResult == "probe_locked");

    const auto unlock = session.beginUnlock();
    CHECK(session.completeUnlock(
        unlock, opa::domain::UnlockOutcome::Unlocked));
    CHECK(results.value == "unlock_success");

    results.failRecord = true;
    observation.state = opa::domain::CurrentState::Unlocked;
    const auto failedRecordProbe = session.beginProbe();
    CHECK(session.completeProbe(failedRecordProbe, observation));
    CHECK(results.value == "unlock_success");
    CHECK(session.state().lastResult == "unlock_success");
    CHECK(session.state().lastResultError.has_value());
    CHECK(
        session.state().lastResultError->code ==
        opa::application::ErrorCode::StorageUnavailable);
    results.failRecord = false;

    opa::domain::AppSettings desired = settings.stored.value;
    desired.residentStartup = true;
    const auto saved = session.saveAndApply(desired);
    CHECK(saved.has_value());
    CHECK(results.value == "settings_saved");
    CHECK(!session.state().lastResultError.has_value());

    startup.failApply = true;
    desired.residentStartup = false;
    const auto savedWithDrift = session.saveAndApply(desired);
    CHECK(savedWithDrift.has_value());
    CHECK(savedWithDrift->startupError.has_value());
    CHECK(results.value == "fatal_Startup");
}

void TestManagementSessionOwnsSettingsFlow() {
    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "fictional-saved-password";
    FakeStartupRegistration startup;
    opa::management::ManagementSession session(settings, startup);

    const auto loaded = session.load();
    CHECK(loaded.has_value());
    auto view = session.viewState();
    CHECK(view.settingsExist);
    CHECK(view.savedCredentialPresent);
    CHECK(!view.startupDesired);
    CHECK(view.startupMatches);

    auto desired = settings.stored.value;
    desired.password = "fictional-replacement-password";
    desired.plaintextRiskAcknowledged = true;
    desired.loginUnlock = true;
    session.updateDraft(desired);
    CHECK(session.viewState().dirty);

    startup.failApply = true;
    const auto saved = session.saveAndApply(desired);
    CHECK(saved.has_value());
    CHECK(saved->startupError.has_value());
    CHECK(settings.stored.value == desired);
    view = session.viewState();
    CHECK(!view.dirty);
    CHECK(view.savedCredentialPresent);
    CHECK(view.startupDesired);
    CHECK(!view.startupMatches);
    CHECK(
        view.presentation.overview ==
        opa::management::OverviewCondition::StartupDrift);
}

void TestManagementSessionResetOwnsCompleteSettings() {
    using opa::domain::AppSettings;
    using opa::domain::ClosePreference;
    using opa::domain::SidebarForm;

    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "fictional-saved-password";
    settings.stored.value.loginUnlock = true;
    settings.stored.value.residentStartup = true;
    settings.stored.value.closePreference = ClosePreference::Resident;
    settings.stored.value.window = {true, 120, 80, 900, 700};
    settings.stored.value.sidebarPresentation = {SidebarForm::Compact, 272};
    FakeStartupRegistration startup;
    opa::management::ManagementSession session(settings, startup);
    CHECK(session.load().has_value());

    const auto reset = session.resetSettings();
    CHECK(reset.has_value());
    CHECK(settings.stored.value == AppSettings{});
    CHECK(session.state().savedSettings == AppSettings{});
    CHECK(session.state().draftSettings == AppSettings{});
    CHECK(session.state().currentWindowPlacement == AppSettings{}.window);
    CHECK(session.state().currentSidebarPresentation ==
          AppSettings{}.sidebarPresentation);
    CHECK(startup.applies == 1);
    CHECK(!session.state().dirty);

    FakeSettingsStore failingSettings;
    failingSettings.stored.exists = true;
    failingSettings.stored.value = settings.stored.value;
    failingSettings.stored.value.password = "fictional-original-password";
    failingSettings.stored.value.window = {true, 45, 55, 810, 610};
    FakeStartupRegistration failingStartup;
    opa::management::ManagementSession failingSession(
        failingSettings, failingStartup);
    CHECK(failingSession.load().has_value());
    AppSettings invalidDraft = failingSession.state().draftSettings;
    invalidDraft.password.clear();
    invalidDraft.loginUnlock = true;
    invalidDraft.closePreference = ClosePreference::Exit;
    failingSession.updateDraft(invalidDraft);
    CHECK(!failingSession.state().draftValid);
    failingSettings.failSave = true;

    const auto failed = failingSession.resetSettings();
    CHECK(!failed.has_value());
    CHECK(failed.error().code == opa::application::ErrorCode::SettingsIo);
    CHECK(failingSettings.stored.value.password ==
          "fictional-original-password");
    CHECK(failingSession.state().draftSettings == invalidDraft);
    CHECK(!failingSession.state().draftValid);
    CHECK(failingSession.state().dirty);
    CHECK(failingStartup.applies == 0);
}

void TestPresentationSettingsStayOutsideFunctionalDraft() {
    using opa::application::Error;
    using opa::application::ErrorCode;
    using opa::domain::AppSettings;
    using opa::domain::ClosePreference;
    using opa::domain::FunctionalSettingsEqual;
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;
    using opa::management::DraftPhase;
    using opa::management::ManagementPresentationModel;

    AppSettings saved;
    saved.password = "fictional-saved-password";
    saved.loginDelaySeconds = 25;
    saved.window = {true, 10, 20, 960, 680};
    saved.sidebarPresentation = {SidebarForm::Expanded, 225};

    AppSettings presentationOnly = saved;
    presentationOnly.window = {true, 30, 40, 1000, 700};
    presentationOnly.sidebarPresentation = {
        SidebarForm::Compact,
        280};
    CHECK(FunctionalSettingsEqual(saved, presentationOnly));
    presentationOnly.closePreference = ClosePreference::Resident;
    CHECK(!FunctionalSettingsEqual(saved, presentationOnly));

    ManagementPresentationModel model;
    model.loadSettings(opa::application::StoredSettings{saved, true});
    model.updatePresentationSettings(
        {true, 30, 40, 1000, 700},
        {SidebarForm::Compact, 280});
    CHECK(!model.state().dirty);
    CHECK(model.state().draftValid);
    CHECK(model.state().draftPhase == DraftPhase::Clean);
    CHECK(model.state().draftSettings.window == saved.window);
    CHECK(
        model.state().draftSettings.sidebarPresentation ==
        saved.sidebarPresentation);
    CHECK(
        model.presentation(1200).sidebar.effectiveForm ==
        SidebarForm::Compact);

    AppSettings draft = model.state().draftSettings;
    draft.password = "fictional-uncommitted-password";
    draft.loginDelaySeconds = 55;
    model.updateDraft(draft);
    model.markDraftInvalid();
    static_cast<void>(model.beginProbe());
    static_cast<void>(model.beginUnlock());
    model.requestUnlockCancellation();
    model.startupFailed(Error{
        ErrorCode::StartupRegistration,
        "fictional-startup-error"});

    model.presentationSettingsSaved(
        {true, 50, 60, 1100, 720},
        {SidebarForm::Expanded, 295});
    CHECK(model.state().savedSettings.password == saved.password);
    CHECK(
        model.state().draftSettings.password ==
        "fictional-uncommitted-password");
    CHECK(model.state().draftSettings.loginDelaySeconds == 55);
    CHECK(model.state().dirty);
    CHECK(!model.state().draftValid);
    CHECK(model.state().draftPhase == DraftPhase::Invalid);
    CHECK(model.state().probeRunning);
    CHECK(model.state().unlockRunning);
    CHECK(model.state().unlockCancelling);
    CHECK(model.state().lastError.has_value());
    CHECK(
        model.state().lastError->code ==
        ErrorCode::StartupRegistration);
    CHECK(
        model.state().savedSettings.sidebarPresentation ==
        (SidebarPresentationPreference{SidebarForm::Expanded, 295}));
    CHECK(
        model.state().draftSettings.sidebarPresentation ==
        model.state().savedSettings.sidebarPresentation);
    CHECK(
        model.presentation(700).sidebar.effectiveForm ==
        SidebarForm::Compact);
    CHECK(model.presentation(700).sidebar.forcedCompact);
    CHECK(
        model.presentation(1000).sidebar.effectiveForm ==
        SidebarForm::Expanded);
}

void TestManagementSessionSavesPresentationInIsolation() {
    using opa::application::ErrorCode;
    using opa::domain::AppSettings;
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;
    using opa::domain::WindowPlacement;
    using opa::management::DraftPhase;

    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "fictional-saved-password";
    settings.stored.value.plaintextRiskAcknowledged = true;
    settings.stored.value.loginDelaySeconds = 20;
    settings.stored.value.window = {true, 10, 20, 960, 680};
    settings.stored.value.sidebarPresentation = {
        SidebarForm::Expanded,
        220};
    FakeStartupRegistration startup;
    FakeLastResultStore lastResult;
    lastResult.value = "already_unlocked";
    opa::management::ManagementSession session(
        settings, startup, &lastResult);
    CHECK(session.load().has_value());

    const WindowPlacement cleanWindow{true, 20, 30, 980, 690};
    const SidebarPresentationPreference cleanSidebar{
        SidebarForm::Compact,
        230};
    CHECK(
        session.savePresentationSettings(cleanWindow, cleanSidebar)
            .has_value());
    CHECK(settings.saves == 1);
    CHECK(startup.applies == 0);
    CHECK(lastResult.records == 0);
    CHECK(!session.state().dirty);
    CHECK(session.state().draftValid);
    CHECK(session.state().draftPhase == DraftPhase::Clean);
    CHECK(settings.stored.value.password == "fictional-saved-password");
    CHECK(settings.stored.value.window == cleanWindow);
    CHECK(settings.stored.value.sidebarPresentation == cleanSidebar);

    AppSettings draft = session.state().draftSettings;
    draft.password = "fictional-uncommitted-password";
    draft.loginDelaySeconds = 45;
    session.updateDraft(draft);
    static_cast<void>(session.beginProbe());
    static_cast<void>(session.beginUnlock());
    session.requestUnlockCancellation();

    const WindowPlacement newWindow{true, 30, 40, 1000, 700};
    const SidebarPresentationPreference newSidebar{
        SidebarForm::Expanded,
        286};
    const auto saved =
        session.savePresentationSettings(newWindow, newSidebar);
    CHECK(saved.has_value());
    CHECK(settings.saves == 2);
    CHECK(startup.applies == 0);
    CHECK(lastResult.records == 0);
    CHECK(settings.stored.value.password == "fictional-saved-password");
    CHECK(settings.stored.value.loginDelaySeconds == 20);
    CHECK(settings.stored.value.window == newWindow);
    CHECK(settings.stored.value.sidebarPresentation == newSidebar);
    CHECK(
        session.state().draftSettings.password ==
        "fictional-uncommitted-password");
    CHECK(session.state().draftSettings.loginDelaySeconds == 45);
    CHECK(session.state().dirty);
    CHECK(session.state().draftValid);
    CHECK(session.state().draftPhase == DraftPhase::Dirty);
    CHECK(session.state().probeRunning);
    CHECK(session.state().unlockRunning);
    CHECK(session.state().unlockCancelling);
    CHECK(
        session.presentation(700).sidebar.effectiveForm ==
        SidebarForm::Compact);
    CHECK(session.presentation(700).sidebar.forcedCompact);
    CHECK(
        session.presentation(1000).sidebar.effectiveForm ==
        SidebarForm::Expanded);
    CHECK(
        session.presentation(1000).sidebar.effectiveExpandedWidth == 286);

    session.markDraftInvalid();
    const WindowPlacement invalidWindow{true, 35, 45, 1010, 710};
    const SidebarPresentationPreference invalidSidebar{
        SidebarForm::Compact,
        270};
    CHECK(
        session.savePresentationSettings(invalidWindow, invalidSidebar)
            .has_value());
    CHECK(settings.saves == 3);
    CHECK(startup.applies == 0);
    CHECK(lastResult.records == 0);
    CHECK(session.state().dirty);
    CHECK(!session.state().draftValid);
    CHECK(session.state().draftPhase == DraftPhase::Invalid);
    CHECK(
        session.state().draftSettings.password ==
        "fictional-uncommitted-password");
    CHECK(
        settings.stored.value.password == "fictional-saved-password");
    CHECK(settings.stored.value.window == invalidWindow);
    CHECK(settings.stored.value.sidebarPresentation == invalidSidebar);

    settings.failSave = true;
    const SidebarPresentationPreference failedSidebar{
        SidebarForm::Compact,
        275};
    const auto failed =
        session.savePresentationSettings(invalidWindow, failedSidebar);
    CHECK(!failed.has_value());
    CHECK(failed.error().code == ErrorCode::SettingsIo);
    CHECK(
        failed.error().diagnostic.find("fictional-uncommitted-password") ==
        std::string::npos);
    CHECK(settings.saves == 3);
    CHECK(startup.applies == 0);
    CHECK(lastResult.records == 0);
    CHECK(
        session.state().savedSettings.sidebarPresentation == invalidSidebar);
    CHECK(
        session.state().draftSettings.sidebarPresentation == invalidSidebar);
    CHECK(
        session.state().currentSidebarPresentation == failedSidebar);
    CHECK(
        session.presentation(1200).sidebar.effectiveForm ==
        SidebarForm::Compact);
    CHECK(session.state().dirty);
    CHECK(!session.state().draftValid);
    CHECK(session.state().draftPhase == DraftPhase::Invalid);
    CHECK(session.state().probeRunning);
    CHECK(session.state().unlockRunning);
    CHECK(session.state().unlockCancelling);
}

void TestPresentationSaveHandlesMissingAndUnusableSettings() {
    using opa::application::Error;
    using opa::application::ErrorCode;
    using opa::domain::AppSettings;
    using opa::domain::ClosePreference;
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;
    using opa::domain::WindowPlacement;
    using opa::management::DraftPhase;

    FakeSettingsStore missing;
    FakeStartupRegistration missingStartup;
    opa::management::ManagementSession missingSession(
        missing, missingStartup);
    CHECK(missingSession.load().has_value());
    CHECK(!missingSession.state().settingsExist);
    AppSettings draft = missingSession.state().draftSettings;
    draft.password = "fictional-uncommitted-password";
    draft.loginUnlock = true;
    draft.closePreference = ClosePreference::Resident;
    missingSession.updateDraft(draft);
    const WindowPlacement window{true, 25, 35, 900, 640};
    const SidebarPresentationPreference sidebar{
        SidebarForm::Compact,
        260};
    CHECK(
        missingSession.savePresentationSettings(window, sidebar)
            .has_value());
    CHECK(missing.saves == 1);
    CHECK(missing.stored.exists);
    CHECK(missing.stored.value.password.empty());
    CHECK(!missing.stored.value.loginUnlock);
    CHECK(
        missing.stored.value.closePreference == ClosePreference::Ask);
    CHECK(missing.stored.value.window == window);
    CHECK(missing.stored.value.sidebarPresentation == sidebar);
    CHECK(missingStartup.applies == 0);
    CHECK(missingSession.state().settingsExist);
    CHECK(missingSession.state().dirty);
    CHECK(
        missingSession.state().draftSettings.password ==
        "fictional-uncommitted-password");
    CHECK(
        missingSession.presentation().firstConfiguration.active);
    CHECK(missingSession.state().draftPhase == DraftPhase::Dirty);

    FakeSettingsStore unusable;
    FakeStartupRegistration unusableStartup;
    opa::management::ManagementSession unusableSession(
        unusable, unusableStartup);
    unusableSession.failSettings(Error{
        ErrorCode::InvalidSettings,
        "fictional-parse-error"});
    unusableSession.markDraftInvalid();
    const auto rejected =
        unusableSession.savePresentationSettings(window, sidebar);
    CHECK(!rejected.has_value());
    CHECK(rejected.error().code == ErrorCode::InvalidSettings);
    CHECK(unusable.saves == 0);
    CHECK(unusableStartup.applies == 0);
    CHECK(!unusableSession.state().settingsUsable);
    CHECK(unusableSession.state().draftPhase == DraftPhase::Invalid);
    CHECK(
        unusableSession.state().draftSettings.sidebarPresentation ==
        SidebarPresentationPreference{});
    CHECK(
        unusableSession.state().currentSidebarPresentation == sidebar);
    CHECK(
        unusableSession.presentation(1200).sidebar.effectiveForm ==
        SidebarForm::Compact);
}

void TestPresentationSaveNormalizesInvalidPublicInputs() {
    using opa::domain::AppSettings;
    using opa::domain::SidebarForm;
    using opa::domain::SidebarPresentationPreference;
    using opa::domain::WindowPlacement;

    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "fictional-saved-password";
    settings.stored.value.plaintextRiskAcknowledged = true;
    settings.stored.value.sidebarPresentation = {
        SidebarForm::Compact,
        250};
    FakeStartupRegistration startup;
    FakeLastResultStore lastResult;
    lastResult.value = "already_unlocked";
    opa::management::ManagementSession session(
        settings, startup, &lastResult);
    CHECK(session.load().has_value());

    const WindowPlacement window{true, 45, 55, 1020, 720};
    const SidebarPresentationPreference invalidSidebar{
        static_cast<SidebarForm>(99),
        999};
    CHECK(
        session.savePresentationSettings(window, invalidSidebar)
            .has_value());

    const SidebarPresentationPreference normalizedSidebar{
        SidebarForm::Expanded,
        std::nullopt};
    CHECK(settings.saves == 1);
    CHECK(startup.applies == 0);
    CHECK(lastResult.records == 0);
    CHECK(lastResult.value == "already_unlocked");
    CHECK(
        settings.stored.value.sidebarPresentation == normalizedSidebar);
    CHECK(
        session.state().savedSettings.sidebarPresentation ==
        normalizedSidebar);
    CHECK(
        session.state().draftSettings.sidebarPresentation ==
        normalizedSidebar);
    CHECK(
        session.state().currentSidebarPresentation == normalizedSidebar);

    AppSettings draft = session.state().draftSettings;
    draft.residentStartup = true;
    session.updateDraft(draft);
    const auto applied = session.saveAndApply(draft);
    CHECK(applied.has_value());
    CHECK(
        settings.stored.value.sidebarPresentation == normalizedSidebar);
}

void TestManagementSessionKeepsSettingsWhenStartupInspectFails() {
    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "fictional-saved-password";
    settings.stored.value.loginUnlock = true;
    FakeStartupRegistration startup;
    startup.failInspect = true;
    opa::management::ManagementSession session(settings, startup);

    const auto loaded = session.load();
    CHECK(loaded.has_value());
    CHECK(loaded->startupError.has_value());
    const auto view = session.viewState();
    CHECK(view.settingsExist);
    CHECK(view.savedCredentialPresent);
    CHECK(!view.startupAvailable);
    CHECK(
        view.lastError ==
        opa::application::ErrorCode::StartupRegistration);
}

void TestPresentationModelRejectsLateResults() {
    opa::management::ManagementPresentationModel presentation;
    opa::application::StoredSettings stored;
    stored.exists = true;
    stored.value.password = "secret";
    presentation.loadSettings(stored);
    CHECK(presentation.state().settingsExist);
    CHECK(!presentation.state().dirty);

    auto draft = stored.value;
    draft.loginDelaySeconds = 45;
    presentation.updateDraft(draft);
    CHECK(presentation.state().dirty);
    presentation.markDraftInvalid();
    CHECK(presentation.state().dirty);

    const auto first = presentation.beginProbe();
    const auto second = presentation.beginProbe();
    opa::domain::UnlockObservation stale;
    stale.diagnostics.verifiedProcessCount = 1;
    CHECK(!presentation.completeProbe(first, stale));
    CHECK(presentation.state().probeRunning);

    opa::domain::UnlockObservation current;
    current.diagnostics.verifiedProcessCount = 2;
    CHECK(presentation.completeProbe(second, current));
    CHECK(!presentation.state().probeRunning);
    CHECK(
        presentation.state()
            .lastObservation->diagnostics.verifiedProcessCount == 2);

    const auto unlock = presentation.beginUnlock();
    presentation.cancelAll();
    CHECK(!presentation.completeUnlock(
        unlock, opa::domain::UnlockOutcome::Unlocked));
    CHECK(!presentation.state().unlockRunning);
}

void TestCurrentStatePresentationContract() {
    using opa::application::Error;
    using opa::application::ErrorCode;
    using opa::domain::CurrentState;
    using opa::domain::IndeterminateReason;
    using opa::domain::LockTargetReadiness;
    using opa::domain::UnlockObservation;
    using opa::management::ManagementPresentation;
    using opa::management::ManagementPresentationModel;
    using opa::management::OverviewCondition;
    struct Case {
        CurrentState state;
        OverviewCondition overview;
        LockTargetReadiness readiness;
        IndeterminateReason reason;
    };
    const std::vector<Case> cases = {
        {CurrentState::NotRunning,
         OverviewCondition::NotRunningOrLocked,
         LockTargetReadiness::None,
         IndeterminateReason::None},
        {CurrentState::Locked,
         OverviewCondition::NotRunningOrLocked,
         LockTargetReadiness::TemporarilyUnavailable,
         IndeterminateReason::None},
        {CurrentState::Unlocked,
         OverviewCondition::Ready,
         LockTargetReadiness::None,
         IndeterminateReason::None},
        {CurrentState::Unsupported,
         OverviewCondition::UnsupportedTarget,
         LockTargetReadiness::None,
         IndeterminateReason::None},
        {CurrentState::Indeterminate,
         OverviewCondition::IndeterminateTarget,
         LockTargetReadiness::None,
         IndeterminateReason::Ambiguous},
    };

    for (const Case& test : cases) {
        ManagementPresentationModel presentation;
        opa::application::StoredSettings stored;
        stored.exists = true;
        stored.value.password = "fictional-test-password";
        presentation.loadSettings(stored);
        presentation.startupUpdated(opa::application::StartupState{
            .desired = false,
            .present = false,
            .matches = true});

        UnlockObservation observation;
        observation.state = test.state;
        observation.readiness = test.readiness;
        observation.indeterminateReason = test.reason;
        const auto generation = presentation.beginProbe();
        CHECK(presentation.completeProbe(generation, observation));

        const ManagementPresentation rendered =
            presentation.presentation();
        CHECK(rendered.currentState == test.state);
        CHECK(!rendered.currentStateFailed);
        CHECK(rendered.overview == test.overview);
        CHECK(
            presentation.state().lastObservation->readiness ==
            test.readiness);
        CHECK(
            presentation.state()
                .lastObservation->indeterminateReason == test.reason);
    }

    ManagementPresentationModel failed;
    opa::application::StoredSettings stored;
    stored.exists = true;
    stored.value.password = "fictional-test-password";
    failed.loadSettings(stored);
    failed.startupUpdated(opa::application::StartupState{
        .desired = false,
        .present = false,
        .matches = true});
    const auto generation = failed.beginProbe();
    CHECK(failed.completeProbe(
        generation,
        std::unexpected(Error{
            ErrorCode::PlatformInitialization,
            "probe_failed"})));
    const ManagementPresentation rendered = failed.presentation();
    CHECK(!rendered.currentState.has_value());
    CHECK(rendered.currentStateFailed);
    CHECK(rendered.overview == OverviewCondition::IndeterminateTarget);
}

void TestManagementSessionRoutesProbeThroughApplication() {
    FakeSettingsStore settings;
    FakeStartupRegistration startup;
    FakeUnlockPlatform unlock;
    opa::domain::UnlockObservation observation;
    observation.state = opa::domain::CurrentState::Indeterminate;
    observation.indeterminateReason =
        opa::domain::IndeterminateReason::Ambiguous;
    observation.diagnostics.verifiedProcessCount = 2;
    unlock.observations = {observation};
    opa::management::ManagementSession session(
        settings,
        startup,
        static_cast<opa::application::UnlockObserver&>(unlock));

    const auto generation = session.beginProbe();
    auto result = session.probe();
    CHECK(result.has_value());
    CHECK(result->state == opa::domain::CurrentState::Indeterminate);
    CHECK(
        result->indeterminateReason ==
        opa::domain::IndeterminateReason::Ambiguous);
    CHECK(session.completeProbe(generation, std::move(result)));

    const auto view = session.viewState();
    CHECK(
        view.presentation.currentState ==
        opa::domain::CurrentState::Indeterminate);
    CHECK(!view.presentation.currentStateFailed);
    CHECK(
        session.state()
            .lastObservation->diagnostics.verifiedProcessCount == 2);
}

void TestManagementProbeHonorsCancellation() {
    FakeSettingsStore settings;
    FakeStartupRegistration startup;
    FakeUnlockPlatform observer;
    FakeGate gate;
    FakeClock clock;
    opa::management::ManagementSession session(
        settings,
        startup,
        observer,
        gate,
        clock);
    std::stop_source stop;
    stop.request_stop();

    const auto result = session.probe(stop.get_token());

    CHECK(!result.has_value());
    CHECK(
        result.error().code ==
        opa::application::ErrorCode::Cancelled);
}

void TestUnlockFailureDoesNotBecomeCurrentStateFailure() {
    using opa::application::Error;
    using opa::application::ErrorCode;
    using opa::domain::CurrentState;
    using opa::domain::UnlockObservation;
    using opa::management::ManagementPresentation;
    using opa::management::ManagementPresentationModel;
    using opa::management::OverviewCondition;
    ManagementPresentationModel presentation;
    opa::application::StoredSettings stored;
    stored.exists = true;
    stored.value.password = "fictional-test-password";
    presentation.loadSettings(stored);
    presentation.startupUpdated(opa::application::StartupState{
        .desired = false,
        .present = false,
        .matches = true});

    UnlockObservation observation;
    observation.state = CurrentState::Unlocked;
    const auto probe = presentation.beginProbe();
    CHECK(presentation.completeProbe(probe, observation));

    const auto unlock = presentation.beginUnlock();
    CHECK(presentation.completeUnlock(
        unlock,
        std::unexpected(Error{
            ErrorCode::SubmitFailed,
            "unlock_failed"})));
    const ManagementPresentation rendered = presentation.presentation();
    CHECK(rendered.currentState == CurrentState::Unlocked);
    CHECK(!rendered.currentStateFailed);
    CHECK(rendered.overview == OverviewCondition::Ready);
}

void TestManagementOperationHostContract() {
    using opa::application::ErrorCode;
    using opa::domain::CurrentState;
    using opa::domain::IndeterminateReason;
    using opa::domain::LockTargetReadiness;
    using opa::domain::UnlockObservation;
    using opa::domain::UnlockOutcome;
    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.password = "secret";
    settings.stored.value.plaintextRiskAcknowledged = true;
    FakeStartupRegistration startup;
    FakeUnlockPlatform unlock;

    UnlockObservation indeterminate;
    indeterminate.state = CurrentState::Indeterminate;
    indeterminate.indeterminateReason =
        IndeterminateReason::Unclassified;
    UnlockObservation locked;
    locked.state = CurrentState::Locked;
    locked.readiness = LockTargetReadiness::Ready;
    UnlockObservation unlocked;
    unlocked.state = CurrentState::Unlocked;
    unlock.observations = {indeterminate, locked, unlocked};

    FakeGate gate;
    FakeClock clock;
    FakeManagementOperationHost host;
    std::vector<opa::management::ManagementEffect> effects;
    {
        opa::management::ManagementSession session(
            settings,
            startup,
            unlock,
            gate,
            clock,
            host);
        CHECK(session.load().has_value());
        session.setEffectSink(
            [&effects](opa::management::ManagementEffect effect) {
                effects.push_back(std::move(effect));
            });

        CHECK(session.startProbe());
        CHECK(!session.startProbe());
        CHECK(session.state().probeRunning);
        host.executeProbe();
        host.deliverProbe();
        CHECK(!session.state().probeRunning);
        CHECK(effects.size() == 1);
        const auto* probe = std::get_if<
            opa::management::ProbeCompletedEffect>(&effects.back());
        CHECK(probe != nullptr);
        CHECK(probe != nullptr && probe->result.has_value());

        opa::management::ManagementUnlockRequest request;
        request.origin = opa::management::ManagementUnlockOrigin::
            ResidentSurface;
        request.timeoutOverride = 30s;
        CHECK(session.startUnlock(request));
        CHECK(session.state().unlockRunning);
        host.executeUnlock();
        host.deliverUnlock();
        CHECK(!session.state().unlockRunning);
        CHECK(effects.size() == 2);
        const auto* completed = std::get_if<
            opa::management::UnlockCompletedEffect>(&effects.back());
        CHECK(completed != nullptr);
        CHECK(
            completed != nullptr &&
            completed->origin ==
                opa::management::ManagementUnlockOrigin::ResidentSurface);
        CHECK(
            completed != nullptr && completed->result.has_value() &&
            *completed->result == UnlockOutcome::Unlocked);

        CHECK(session.startProbe());
        host.executeProbe();
        session.cancelAll();
        host.deliverProbe();
        CHECK(effects.size() == 2);
        CHECK(!session.state().probeRunning);

        CHECK(session.startUnlock({}));
        session.cancelUnlock();
        CHECK(session.state().unlockCancelling);
        CHECK(host.unlockCancellations == 1);
        host.executeUnlock();
        host.deliverUnlock();
        CHECK(!session.state().unlockRunning);
        CHECK(!session.state().unlockCancelling);
        CHECK(effects.size() == 3);
        completed = std::get_if<
            opa::management::UnlockCompletedEffect>(&effects.back());
        CHECK(completed != nullptr);
        CHECK(
            completed != nullptr && !completed->result.has_value() &&
            completed->result.error().code == ErrorCode::Cancelled);
    }
    CHECK(host.shutdowns == 1);
}

void TestManagementSessionShutdownHandshake() {
    FakeSettingsStore settings;
    FakeStartupRegistration startup;
    FakeUnlockPlatform unlock;
    FakeGate gate;
    FakeClock clock;
    FakeManagementOperationHost host;
    std::vector<opa::management::ManagementEffect> effects;
    bool drained = false;
    bool duplicateDrained = false;

    {
        opa::management::ManagementSession session(
            settings,
            startup,
            unlock,
            gate,
            clock,
            host);
        session.setEffectSink(
            [&effects](opa::management::ManagementEffect effect) {
                effects.push_back(std::move(effect));
            });

        CHECK(session.startProbe());
        host.executeProbe();

        session.beginShutdown([&drained] {
            drained = true;
        });

        CHECK(!drained);
        CHECK(!session.startProbe());
        CHECK(!session.startUnlock({}));

        session.beginShutdown([&duplicateDrained] {
            duplicateDrained = true;
        });

        host.deliverProbe();
        CHECK(effects.empty());

        host.completeShutdown();
        CHECK(drained);
        CHECK(!duplicateDrained);
    }
}

void TestCloseDecisionContract() {
    FakeSettingsStore settings;
    settings.stored.exists = true;
    settings.stored.value.closePreference =
        opa::domain::ClosePreference::Resident;
    FakeStartupRegistration startup;
    opa::management::ManagementSession session(settings, startup);
    CHECK(session.load().has_value());

    auto decision = session.decideClose(
        false,
        std::nullopt,
        false);
    CHECK(
        decision.disposition ==
        opa::management::CloseDisposition::Resident);

    decision = session.decideClose(true, std::nullopt, false);
    CHECK(
        decision.disposition ==
        opa::management::CloseDisposition::Exit);

    auto draft = session.state().draftSettings;
    draft.password = "fictional-uncommitted-password";
    session.updateDraft(draft);
    CHECK(session.state().dirty);

    settings.failSave = true;
    decision = session.decideClose(
        false,
        opa::domain::ClosePreference::Exit,
        true);
    CHECK(
        decision.disposition ==
        opa::management::CloseDisposition::Exit);
    CHECK(decision.rememberError.has_value());

    settings.failSave = false;
    decision = session.decideClose(
        false,
        opa::domain::ClosePreference::Exit,
        true);
    CHECK(
        decision.disposition ==
        opa::management::CloseDisposition::Exit);
    CHECK(!decision.rememberError.has_value());
    CHECK(
        session.state().savedSettings.closePreference ==
        opa::domain::ClosePreference::Exit);
    CHECK(session.state().draftSettings.password ==
          "fictional-uncommitted-password");
    CHECK(session.state().dirty);
}

void TestApplicationLifecycleOwnsSurfacePresence() {
    using opa::application::ApplicationLifecycle;
    using opa::application::ApplicationPresence;

    ApplicationLifecycle lifecycle;
    CHECK(!lifecycle.configured());
    CHECK(lifecycle.presence() == ApplicationPresence::Unconfigured);
    CHECK(!lifecycle.consumeFocusPasswordRequest());

    CHECK(lifecycle.configureHidden());
    CHECK(lifecycle.configured());
    CHECK(lifecycle.presence() == ApplicationPresence::Hidden);
    CHECK(!lifecycle.configureHidden());

    CHECK(lifecycle.enterResidentMode());
    CHECK(
        lifecycle.presence() ==
        ApplicationPresence::ResidentSurface);

    CHECK(lifecycle.showManagementWindow(true));
    CHECK(
        lifecycle.presence() ==
        ApplicationPresence::ManagementWindow);
    CHECK(lifecycle.consumeFocusPasswordRequest());
    CHECK(!lifecycle.consumeFocusPasswordRequest());

    CHECK(lifecycle.showManagementWindow(false));
    CHECK(lifecycle.beginShutdown());
    CHECK(lifecycle.stopping());
    CHECK(!lifecycle.beginShutdown());
    CHECK(!lifecycle.showManagementWindow(true));
    CHECK(!lifecycle.enterResidentMode());
    CHECK(!lifecycle.consumeFocusPasswordRequest());
}

void TestPresentationContract() {
    using opa::domain::CurrentState;
    using opa::domain::UnlockObservation;
    using opa::domain::UnlockOutcome;
    using opa::management::AccessibilityReadiness;
    using opa::management::DraftPhase;
    using opa::management::ManagementDestination;
    using opa::management::ManagementEntryIntent;
    using opa::management::ManagementPresentationModel;
    using opa::management::OverviewCondition;
    using opa::management::PresentationAction;
    using opa::management::TextKey;
    ManagementPresentationModel presentation;
    opa::application::StoredSettings stored;
    presentation.loadSettings(stored);
    presentation.startupUpdated(opa::application::StartupState{
        .desired = false,
        .present = false,
        .matches = true});

    auto rendered = presentation.presentation();
    CHECK(rendered.destination == ManagementDestination::Overview);
    CHECK(rendered.overview == OverviewCondition::CredentialMissing);
    CHECK(rendered.primaryAction == PresentationAction::FocusPassword);
    CHECK(rendered.firstConfiguration.active);

    presentation.enter(ManagementEntryIntent::SetupCommand);
    rendered = presentation.presentation();
    CHECK(
        rendered.destination ==
        ManagementDestination::AutomaticUnlock);
    CHECK(rendered.focusPasswordRequested);
    CHECK(presentation.consumeFocusPasswordRequest());
    CHECK(!presentation.consumeFocusPasswordRequest());
    presentation.selectDestination(ManagementDestination::ResidentMode);
    presentation.enter(ManagementEntryIntent::ResidentReopen);
    CHECK(
        presentation.presentation().destination ==
        ManagementDestination::ResidentMode);
    presentation.enter(ManagementEntryIntent::ManualOpen);
    CHECK(
        presentation.presentation().destination ==
        ManagementDestination::Overview);

    stored.exists = true;
    stored.value.password = "fictional-test-password";
    stored.value.loginUnlock = true;
    presentation.loadSettings(stored);
    presentation.accessibilityUpdated(
        AccessibilityReadiness::FirstAuthorizationRequired);
    rendered = presentation.presentation();
    CHECK(
        rendered.overview ==
        OverviewCondition::FirstAuthorizationRequired);
    CHECK(
        rendered.primaryAction ==
        PresentationAction::RequestFirstAuthorization);

    presentation.accessibilityUpdated(
        AccessibilityReadiness::RecoveryRequired);
    CHECK(
        presentation.presentation().overview ==
        OverviewCondition::PermissionRecoveryRequired);
    presentation.accessibilityUpdated(
        AccessibilityReadiness::Granted);
    presentation.startupUpdated(opa::application::StartupState{
        .desired = true,
        .present = false,
        .matches = false});
    CHECK(
        presentation.presentation().overview ==
        OverviewCondition::StartupDrift);
    CHECK(
        presentation.presentation().primaryAction ==
        PresentationAction::RepairStartup);

    auto draft = stored.value;
    draft.loginDelaySeconds = 30;
    presentation.updateDraft(draft);
    rendered = presentation.presentation();
    CHECK(rendered.draftPhase == DraftPhase::Dirty);
    CHECK(rendered.primaryAction == PresentationAction::SaveAndApply);
    CHECK(!rendered.contextualActionEnabled);
    presentation.markDraftInvalid();
    CHECK(
        presentation.presentation().draftPhase == DraftPhase::Invalid);

    presentation.settingsSaved(
        stored.value,
        opa::application::StartupState{
            .desired = true,
            .present = true,
            .matches = true});
    CHECK(presentation.presentation().draftPhase == DraftPhase::Saved);
    presentation.acknowledgeSaved();
    CHECK(presentation.presentation().draftPhase == DraftPhase::Clean);

    UnlockObservation observation;
    observation.state = CurrentState::Unlocked;
    observation.diagnostics.verifiedProcessCount = 1;
    const auto probe = presentation.beginProbe();
    CHECK(presentation.completeProbe(probe, observation));
    rendered = presentation.presentation();
    CHECK(rendered.currentState == CurrentState::Unlocked);
    CHECK(rendered.overview == OverviewCondition::Ready);
    CHECK(
        rendered.primaryAction ==
        PresentationAction::ManualUnlockTest);

    const auto unlock = presentation.beginUnlock();
    CHECK(
        presentation.presentation().overview ==
        OverviewCondition::UnlockRunning);
    presentation.requestUnlockCancellation();
    CHECK(
        presentation.presentation().overview ==
        OverviewCondition::UnlockCancelling);
    CHECK(presentation.completeUnlock(unlock, UnlockOutcome::Unlocked));
    CHECK(
        TextKey(presentation.presentation().overview) ==
        "overview.ready");
}

void TestStableCliContract() {
    using opa::application::ErrorCode;
    using opa::domain::UnlockOutcome;

    CHECK(
        opa::cli::StatusCode(ErrorCode::CredentialMissing) ==
        "credential_missing");
    CHECK(opa::cli::ExitCode(ErrorCode::CredentialMissing) == 4);
    CHECK(
        opa::cli::StatusCode(
            ErrorCode::CredentialRiskAcknowledgementRequired) ==
        "plaintext_risk_acknowledgement_required");
    CHECK(
        opa::cli::ExitCode(
            ErrorCode::CredentialRiskAcknowledgementRequired) == 4);
    CHECK(
        opa::cli::StatusCode(ErrorCode::UnsupportedPlatform) ==
        "unsupported_platform");
    CHECK(opa::cli::ExitCode(ErrorCode::UnsupportedPlatform) == 69);
    CHECK(
        opa::cli::StatusCode(UnlockOutcome::AlreadyUnlocked) ==
        "already_unlocked");
    CHECK(opa::cli::ExitCode(UnlockOutcome::Unlocked) == 0);
}

void TestUninstallRequiresStartupResetWithoutDrift() {
    using opa::application::CanBeginUninstallPreparation;
    using opa::application::CanProceedWithUninstallAfterStartupReset;
    using opa::application::CanRetainApplicationDataAfterInvalidSettings;
    using opa::application::Error;
    using opa::application::ErrorCode;
    using opa::application::SaveAndApplyResult;

    CHECK(CanBeginUninstallPreparation(false, false));
    CHECK(!CanBeginUninstallPreparation(true, false));
    CHECK(!CanBeginUninstallPreparation(false, true));
    CHECK(!CanBeginUninstallPreparation(true, true));

    std::expected<SaveAndApplyResult, Error> reset = SaveAndApplyResult{};
    CHECK(CanProceedWithUninstallAfterStartupReset(reset));

    reset->startupError = Error{
        ErrorCode::StartupRegistration,
        "startup_reset_failed",
        1};
    CHECK(!CanProceedWithUninstallAfterStartupReset(reset));

    const std::expected<SaveAndApplyResult, Error> saveFailed =
        std::unexpected(Error{ErrorCode::SettingsIo, "settings_save_failed", 2});
    CHECK(!CanProceedWithUninstallAfterStartupReset(saveFailed));

    CHECK(CanRetainApplicationDataAfterInvalidSettings(
        false, false, true));
    CHECK(CanRetainApplicationDataAfterInvalidSettings(
        true, true, true));
    CHECK(!CanRetainApplicationDataAfterInvalidSettings(
        true, false, true));
    CHECK(CanRetainApplicationDataAfterInvalidSettings(
        true, false, false));
}

}  // namespace

int main() {
    TestSettingsCodec();
    TestDraftValidation();
    TestSidebarSettingsCodec();
    TestSidebarPresentationResolver();
    TestUnlockAndConfirmation();
    TestAmbiguityFailsAfterStableSamples();
    TestTemporarilyUnavailableTargetKeepsPolling();
    TestLaunchAndTimeout();
    TestAlreadyRunning();
    TestApplicationCoreSaveAndApply();
    TestApplicationCoreRequiresPlaintextRiskAcknowledgement();
    TestStableUpdateProviderShipsDisabled();
    TestLastResultCapability();
    TestProbeStatusCodes();
    TestManagementSessionOwnsLastResultFlow();
    TestManagementSessionOwnsSettingsFlow();
    TestManagementSessionResetOwnsCompleteSettings();
    TestPresentationSettingsStayOutsideFunctionalDraft();
    TestManagementSessionSavesPresentationInIsolation();
    TestPresentationSaveHandlesMissingAndUnusableSettings();
    TestPresentationSaveNormalizesInvalidPublicInputs();
    TestManagementSessionKeepsSettingsWhenStartupInspectFails();
    TestPresentationModelRejectsLateResults();
    TestCurrentStatePresentationContract();
    TestManagementSessionRoutesProbeThroughApplication();
    TestManagementProbeHonorsCancellation();
    TestUnlockFailureDoesNotBecomeCurrentStateFailure();
    TestManagementOperationHostContract();
    TestManagementSessionShutdownHandshake();
    TestCloseDecisionContract();
    TestApplicationLifecycleOwnsSurfacePresence();
    TestPresentationContract();
    TestStableCliContract();
    TestUninstallRequiresStartupResetWithoutDrift();

    if (failures != 0) {
        std::cerr << failures << " test(s) failed\n";
        return 1;
    }
    std::cout << "All core tests passed\n";
    return 0;
}
