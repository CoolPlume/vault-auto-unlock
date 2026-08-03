#include "application/error.h"
#include "application/settings/settings_codec.h"
#include "domain/settings.h"
#include "platform/macos/accessibility_authorization_macos.h"
#include "platform/macos/last_result_store_macos.h"
#include "platform/macos/settings_macos.h"
#include "platform/macos/ui_smoke_mode_macos.h"

#include <cerrno>
#include <cstdlib>
#include <sys/stat.h>
#include <unistd.h>

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>

namespace {

int syncCallCount = 0;

int SuccessfulSync(const int descriptor) {
    static_cast<void>(descriptor);
    return 0;
}

int CountingSync(const int descriptor) {
    static_cast<void>(descriptor);
    ++syncCallCount;
    return 0;
}

int FailingSync(const int descriptor) {
    static_cast<void>(descriptor);
    errno = EIO;
    return -1;
}

class TemporaryDirectory final {
public:
    TemporaryDirectory() {
        std::string pattern =
            (std::filesystem::temp_directory_path() /
             "opa-macos-settings-XXXXXX")
                .string();
        if (char* created = ::mkdtemp(pattern.data()); created != nullptr) {
            path_ = created;
        }
    }

    ~TemporaryDirectory() {
        std::error_code error;
        std::filesystem::remove_all(path_, error);
    }

    TemporaryDirectory(const TemporaryDirectory&) = delete;
    TemporaryDirectory& operator=(const TemporaryDirectory&) = delete;

    [[nodiscard]] const std::filesystem::path& path() const noexcept {
        return path_;
    }

private:
    std::filesystem::path path_;
};

void WriteFile(
    const std::filesystem::path& path,
    const std::string& value) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    output << value;
}

[[nodiscard]] std::string ReadFile(
    const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    return std::string(
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>());
}

[[nodiscard]] opa::macos::MacSettingsLocations Locations(
    const std::filesystem::path& root) {
    const auto support = root / "support";
    const auto legacySupport = root / "legacy-support";
    return opa::macos::MacSettingsLocations{
        support,
        support / "settings.ini",
        support / "last-status.txt",
        legacySupport / "settings.ini",
        support / "settings-migration-completed",
        support / "plaintext-risk-acknowledged"};
}

bool Expect(const bool condition, const char* message) {
    if (!condition) {
        std::cerr << "FAIL: " << message << '\n';
    }
    return condition;
}

bool TestLegacyApplicationSettingsMigrateOnceAndRemainAuthoritative() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());

    opa::domain::AppSettings source;
    source.password = "full-settings-password";
    source.loginUnlock = true;
    source.residentStartup = true;
    source.loginDelaySeconds = 7;
    source.unlockTimeoutSeconds = 42;
    source.closePreference = opa::domain::ClosePreference::Resident;
    auto serialized = opa::application::SerializeSettings(source);
    if (!serialized) {
        return Expect(false, "serialize bootstrap source");
    }
    WriteFile(locations.legacySettingsFile, *serialized);

    opa::macos::MacSettingsStore store(locations);
    auto loaded = store.load();
    opa::domain::AppSettings expected = source;
    expected.password.clear();
    expected.loginUnlock = false;
    expected.residentStartup = false;
    expected.plaintextRiskAcknowledged = false;
    bool ok = Expect(loaded.has_value(), "load legacy application settings") &&
        Expect(loaded->exists, "migrated settings exist") &&
        Expect(
            loaded->value == expected,
            "automatic migration keeps only non-sensitive settings") &&
        Expect(
            loaded->value.password.empty(),
            "automatic migration never imports the legacy password") &&
        Expect(
            !loaded->value.loginUnlock &&
                !loaded->value.residentStartup,
            "automatic migration disables both startup behaviors") &&
        Expect(
            loaded->value.loginDelaySeconds == source.loginDelaySeconds &&
                loaded->value.unlockTimeoutSeconds == source.unlockTimeoutSeconds &&
                loaded->value.closePreference == source.closePreference,
            "automatic migration preserves other non-sensitive preferences") &&
        Expect(
            ReadFile(locations.settingsFile).find("full-settings-password") ==
                std::string::npos,
            "migrated target contains no legacy credential") &&
        Expect(
            ReadFile(locations.legacySettingsFile) == *serialized,
            "legacy settings remain unchanged") &&
        Expect(
            !std::filesystem::exists(
                locations.plaintextRiskAcknowledgementFile),
            "migration never synthesizes risk acknowledgement") &&
        Expect(
            std::filesystem::is_regular_file(locations.migrationMarkerFile),
            "successful migration records a one-time marker");

    opa::domain::AppSettings changedSource = source;
    changedSource.password = "changed-source";
    auto changedSerialized = opa::application::SerializeSettings(changedSource);
    if (!changedSerialized) {
        return Expect(false, "serialize changed bootstrap source");
    }
    WriteFile(locations.legacySettingsFile, *changedSerialized);

    auto second = store.load();
    ok = Expect(second.has_value(), "reload authoritative target") && ok;
    if (second) {
        ok = Expect(
                 second->value == expected,
                 "sanitized target ignores changed legacy source") &&
            ok;
    }

    struct stat status {};
    ok = Expect(
             ::stat(locations.settingsFile.c_str(), &status) == 0,
             "stat migrated target") &&
        ok;
    ok = Expect(
             (status.st_mode & 0777) == 0600,
             "migrated target mode is 0600") &&
        ok;

    std::filesystem::remove(locations.settingsFile);
    auto afterTargetRemoval = store.load();
    ok = Expect(afterTargetRemoval.has_value(), "load after target removal") &&
        Expect(!afterTargetRemoval->exists, "one-time marker prevents reimport") &&
        Expect(
            !std::filesystem::exists(locations.settingsFile),
            "one-time migration does not recreate removed settings") &&
        ok;
    return ok;
}

bool TestMissingAccessibilityAuthorizationHistoryIsFirstAuthorization() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore store(marker);

    const auto observed = store.observed();
    return Expect(observed.has_value(), "read missing authorization history") &&
        Expect(!*observed, "missing history selects first authorization") &&
        Expect(
            !std::filesystem::exists(marker),
            "reading history does not create marker");
}

bool TestAccessibilityAuthorizationHistoryCanBeRecorded() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore store(marker);

    const auto recorded = store.recordObserved();
    const auto observed = store.observed();
    struct stat status {};
    return Expect(recorded.has_value(), "record authorization history") &&
        Expect(observed.has_value() && *observed, "reload recorded history") &&
        Expect(::stat(marker.c_str(), &status) == 0, "stat history marker") &&
        Expect(S_ISREG(status.st_mode), "history marker is regular") &&
        Expect(
            (status.st_mode & 0777) == 0600,
            "history marker mode is 0600") &&
        Expect(ReadFile(marker).empty(), "history marker has no contents");
}

bool TestAccessibilityAuthorizationHistoryIsIdempotent() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore first(marker);
    opa::macos::MacAccessibilityAuthorizationHistoryStore second(marker);

    const auto firstRecord = first.recordObserved();
    const auto secondRecord = second.recordObserved();
    const auto observed = second.observed();
    return Expect(firstRecord.has_value(), "record history once") &&
        Expect(secondRecord.has_value(), "record history repeatedly") &&
        Expect(
            observed.has_value() && *observed,
            "repeated record preserves history");
}

bool TestExistingAccessibilityAuthorizationHistoryAvoidsResynchronization() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore initial(marker);
    if (auto recorded = initial.recordObserved(); !recorded) {
        return Expect(false, "create history before resynchronization");
    }

    syncCallCount = 0;
    opa::macos::MacAccessibilityAuthorizationHistoryStore existing(
        marker, CountingSync, CountingSync);
    const auto recorded = existing.recordObserved();
    return Expect(recorded.has_value(), "accept existing history") &&
        Expect(
            syncCallCount == 0,
            "existing history avoids repeated synchronization");
}

bool TestSettingsResetPreservesAccessibilityAuthorizationHistory() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());
    const auto marker =
        locations.supportDirectory /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(marker);
    opa::macos::MacSettingsStore settings(locations);

    const auto recorded = history.recordObserved();
    const auto reset = settings.save(opa::domain::AppSettings{});
    const auto observed = history.observed();
    return Expect(recorded.has_value(), "record history before reset") &&
        Expect(reset.has_value(), "reset settings") &&
        Expect(
            observed.has_value() && *observed,
            "settings reset preserves authorization history");
}

bool TestDeletingAppDataClearsAccessibilityAuthorizationHistory() {
    TemporaryDirectory temporary;
    const auto support = temporary.path() / "support";
    const auto marker =
        support / "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(marker);

    const auto recorded = history.recordObserved();
    std::error_code error;
    std::filesystem::remove_all(support, error);
    const auto observed = history.observed();
    return Expect(recorded.has_value(), "record history before app data deletion") &&
        Expect(!error, "delete application data") &&
        Expect(
            observed.has_value() && !*observed,
            "deleted application data clears history");
}

bool TestInvalidAccessibilityAuthorizationHistoryIsRejected() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    std::filesystem::create_directories(marker);
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(marker);

    const auto observed = history.observed();
    return Expect(!observed.has_value(), "reject directory history marker") &&
        Expect(
            observed.error().diagnostic ==
                "accessibility_history_not_regular",
            "invalid history has stable diagnostic");
}

bool TestAccessibilityAuthorizationHistorySymlinkIsRejected() {
    TemporaryDirectory temporary;
    const auto support = temporary.path() / "support";
    const auto target = support / "target";
    const auto marker =
        support / "accessibility-authorization-history";
    WriteFile(target, "sentinel");
    std::filesystem::create_symlink(target, marker);
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(marker);

    const auto observed = history.observed();
    const auto recorded = history.recordObserved();
    return Expect(!observed.has_value(), "reject symlink history marker") &&
        Expect(
            observed.error().diagnostic ==
                "accessibility_history_not_regular",
            "symlink read has stable diagnostic") &&
        Expect(!recorded.has_value(), "reject recording through symlink") &&
        Expect(
            recorded.error().diagnostic ==
                "accessibility_history_not_regular",
            "symlink record has stable diagnostic") &&
        Expect(
            std::filesystem::is_symlink(marker),
            "history marker remains a symlink") &&
        Expect(ReadFile(target) == "sentinel", "symlink target is unchanged");
}

bool TestAccessibilityAuthorizationHistoryWriteFailureIsDiagnosable() {
    TemporaryDirectory temporary;
    const auto parent = temporary.path() / "not-a-directory";
    WriteFile(parent, "blocking file");
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(
        parent / "accessibility-authorization-history");

    const auto recorded = history.recordObserved();
    return Expect(!recorded.has_value(), "surface history write failure") &&
        Expect(
            recorded.error().diagnostic ==
                "accessibility_history_directory",
            "history write failure has stable diagnostic");
}

bool TestAccessibilityGuidanceUsesCurrentAuthorizationAndHistory() {
    using opa::macos::AccessibilityAuthorizationHistoryError;
    using opa::macos::AccessibilityAuthorizationState;
    using opa::macos::AccessibilityGuidance;
    using opa::macos::AccessibilityGuidanceFor;

    return Expect(
               AccessibilityGuidanceFor(
                   AccessibilityAuthorizationState{true, false, {}}) ==
                   AccessibilityGuidance::Granted,
               "current authorization selects granted") &&
        Expect(
            AccessibilityGuidanceFor(
                AccessibilityAuthorizationState{false, false, {}}) ==
                AccessibilityGuidance::FirstAuthorization,
            "missing history selects first authorization") &&
        Expect(
            AccessibilityGuidanceFor(
                AccessibilityAuthorizationState{false, true, {}}) ==
                AccessibilityGuidance::PermissionRecovery,
            "observed history selects permission recovery") &&
        Expect(
            AccessibilityGuidanceFor(
                AccessibilityAuthorizationState{
                    false,
                    false,
                    AccessibilityAuthorizationHistoryError{"read_error"}}) ==
                AccessibilityGuidance::PermissionRecovery,
            "history read error selects permission recovery");
}

bool TestOnlyFirstAuthorizationMayRequestSystemPrompt() {
    using opa::macos::AccessibilityGuidance;
    using opa::macos::AccessibilityGuidanceMayRequestAuthorization;

    return Expect(
               AccessibilityGuidanceMayRequestAuthorization(
                   AccessibilityGuidance::FirstAuthorization),
               "first authorization may request system prompt") &&
        Expect(
            !AccessibilityGuidanceMayRequestAuthorization(
                AccessibilityGuidance::PermissionRecovery),
            "permission recovery never requests system prompt") &&
        Expect(
            !AccessibilityGuidanceMayRequestAuthorization(
                AccessibilityGuidance::Granted),
            "granted authorization never requests system prompt");
}

bool TestHistoryWriteFailureDoesNotOverrideCurrentAuthorization() {
    TemporaryDirectory temporary;
    const auto parent = temporary.path() / "not-a-directory";
    WriteFile(parent, "blocking file");
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(
        parent / "accessibility-authorization-history");

    const auto state =
        opa::macos::ObserveAccessibilityAuthorization(true, history);
    return Expect(state.trusted, "current authorization remains trusted") &&
        Expect(
            state.historyObserved,
            "trusted observation counts in the current process") &&
        Expect(
            state.historyError.has_value(),
            "history write failure remains diagnosable");
}

bool TestInitialAuthorizationSuccessRecordsHistoryImmediately() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(marker);

    const auto state =
        opa::macos::RecordInitialAccessibilityAuthorizationResult(
            true, history);
    opa::macos::MacAccessibilityAuthorizationHistoryStore reloaded(marker);
    const auto observed = reloaded.observed();
    return Expect(state.trusted, "initial authorization remains trusted") &&
        Expect(
            state.historyObserved,
            "initial authorization observes history immediately") &&
        Expect(
            !state.historyError.has_value(),
            "initial authorization records without error") &&
        Expect(
            observed.has_value() && *observed,
            "initial authorization persists history before refresh");
}

bool TestHistoryFileSyncFailureDoesNotOverrideCurrentAuthorization() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(
        marker, FailingSync, SuccessfulSync);

    const auto state =
        opa::macos::ObserveAccessibilityAuthorization(true, history);
    return Expect(state.trusted, "file sync failure remains trusted") &&
        Expect(state.historyObserved, "file sync failure observes history") &&
        Expect(state.historyError.has_value(), "file sync failure is reported") &&
        Expect(
            state.historyError->diagnostic ==
                "accessibility_history_file_sync",
            "file sync failure has stable diagnostic") &&
        Expect(
            state.historyError->nativeCode == EIO,
            "file sync failure preserves native code");
}

bool TestHistoryParentSyncFailureDoesNotOverrideCurrentAuthorization() {
    TemporaryDirectory temporary;
    const auto marker =
        temporary.path() / "support" /
        "accessibility-authorization-history";
    opa::macos::MacAccessibilityAuthorizationHistoryStore history(
        marker, SuccessfulSync, FailingSync);

    const auto state =
        opa::macos::ObserveAccessibilityAuthorization(true, history);
    return Expect(state.trusted, "parent sync failure remains trusted") &&
        Expect(state.historyObserved, "parent sync failure observes history") &&
        Expect(
            state.historyError.has_value(),
            "parent sync failure is reported") &&
        Expect(
            state.historyError->diagnostic ==
                "accessibility_history_parent_sync",
            "parent sync failure has stable diagnostic") &&
        Expect(
            state.historyError->nativeCode == EIO,
            "parent sync failure preserves native code");
}

bool TestRecoveredHistoryReadErrorClears() {
    using opa::macos::AccessibilityAuthorizationHistoryError;
    using opa::macos::AccessibilityAuthorizationSessionState;
    using opa::macos::AccessibilityAuthorizationState;
    using opa::macos::ApplyAccessibilityAuthorizationObservation;

    AccessibilityAuthorizationSessionState session;
    auto failed = ApplyAccessibilityAuthorizationObservation(
        AccessibilityAuthorizationState{
            false,
            false,
            AccessibilityAuthorizationHistoryError{"read_error"}},
        session);
    auto recovered = ApplyAccessibilityAuthorizationObservation(
        AccessibilityAuthorizationState{},
        session);
    return Expect(failed.historyError.has_value(), "read error is reported") &&
        Expect(
            !recovered.historyError.has_value(),
            "recovered history read clears diagnostic") &&
        Expect(
            !recovered.historyObserved,
            "clean missing history remains first authorization");
}

bool TestHistoryWriteErrorPersistsUntilSuccessfulRecord() {
    using opa::macos::AccessibilityAuthorizationHistoryError;
    using opa::macos::AccessibilityAuthorizationSessionState;
    using opa::macos::AccessibilityAuthorizationState;
    using opa::macos::ApplyAccessibilityAuthorizationObservation;

    AccessibilityAuthorizationSessionState session;
    auto failedWrite = ApplyAccessibilityAuthorizationObservation(
        AccessibilityAuthorizationState{
            true,
            true,
            AccessibilityAuthorizationHistoryError{"write_error"}},
        session);
    auto permissionLost = ApplyAccessibilityAuthorizationObservation(
        AccessibilityAuthorizationState{},
        session);
    auto recorded = ApplyAccessibilityAuthorizationObservation(
        AccessibilityAuthorizationState{true, true, {}},
        session);
    return Expect(
               failedWrite.historyError.has_value(),
               "write error is reported") &&
        Expect(
            permissionLost.historyObserved,
            "trusted session selects permission recovery") &&
        Expect(
            permissionLost.historyError.has_value(),
            "write error persists while permission is missing") &&
        Expect(
            !recorded.historyError.has_value(),
            "successful trusted record clears write error");
}

bool TestInvalidLegacyApplicationSettingsDoNotCreateTarget() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());
    WriteFile(
        locations.legacySettingsFile,
        "[Startup]\nLoginUnlock=maybe\n");

    opa::macos::MacSettingsStore store(locations);
    auto loaded = store.load();
    return Expect(!loaded.has_value(), "invalid legacy settings are rejected") &&
        Expect(
            loaded.error().code ==
                opa::application::ErrorCode::InvalidSettings,
            "invalid legacy settings return InvalidSettings") &&
        Expect(
            !std::filesystem::exists(locations.settingsFile),
            "invalid legacy settings create no target") &&
        Expect(
            !std::filesystem::exists(locations.migrationMarkerFile),
            "failed validation does not consume the migration");
}

bool TestPlaintextRiskAcknowledgementIsPrivateAndIdempotent() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());

    auto missing = opa::macos::PlaintextRiskAcknowledged(
        locations.plaintextRiskAcknowledgementFile);
    auto first = opa::macos::RecordPlaintextRiskAcknowledgement(
        locations.plaintextRiskAcknowledgementFile);
    auto second = opa::macos::RecordPlaintextRiskAcknowledgement(
        locations.plaintextRiskAcknowledgementFile);
    auto acknowledged = opa::macos::PlaintextRiskAcknowledged(
        locations.plaintextRiskAcknowledgementFile);
    struct stat status {};
    return Expect(missing.has_value() && !*missing, "risk starts unacknowledged") &&
        Expect(first.has_value(), "record plaintext risk acknowledgement") &&
        Expect(second.has_value(), "acknowledgement is idempotent") &&
        Expect(
            acknowledged.has_value() && *acknowledged,
            "acknowledgement persists") &&
        Expect(
            ::stat(
                locations.plaintextRiskAcknowledgementFile.c_str(),
                &status) == 0,
            "stat plaintext acknowledgement") &&
        Expect(
            (status.st_mode & 0777) == 0600,
            "plaintext acknowledgement mode is 0600") &&
        Expect(
            ReadFile(locations.plaintextRiskAcknowledgementFile).empty(),
            "plaintext acknowledgement contains no credential material");
}

bool TestSettingsLoadDerivesPlaintextRiskFromIndependentMarker() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());
    opa::macos::MacSettingsStore store(locations);
    opa::domain::AppSettings settings;
    settings.password = "derived-risk-state";

    const auto saved = store.save(settings);
    auto before = store.load();
    const auto acknowledged =
        opa::macos::RecordPlaintextRiskAcknowledgement(
            locations.plaintextRiskAcknowledgementFile);
    auto after = store.load();
    const std::string persisted = ReadFile(locations.settingsFile);
    return Expect(saved.has_value(), "save settings before risk marker") &&
        Expect(
            before.has_value() && !before->value.plaintextRiskAcknowledged,
            "missing marker derives an unacknowledged runtime field") &&
        Expect(acknowledged.has_value(), "record independent risk marker") &&
        Expect(
            after.has_value() && after->value.plaintextRiskAcknowledged,
            "present marker derives an acknowledged runtime field") &&
        Expect(
            persisted.find("plaintextRiskAcknowledged") == std::string::npos,
            "runtime acknowledgement field is never serialized");
}

bool TestSavePreservesFutureSettingsFormatByteForByte() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());
    opa::macos::MacSettingsStore store(locations);

    opa::domain::AppSettings original;
    original.password = "future-password";
    auto serialized = opa::application::SerializeSettings(original);
    if (!serialized) {
        return Expect(false, "serialize future-version fixture");
    }
    const std::string current =
        "FormatVersion=" +
        std::to_string(opa::application::kCurrentSettingsFormatVersion);
    const std::string future =
        "FormatVersion=" +
        std::to_string(opa::application::kCurrentSettingsFormatVersion + 1);
    const auto at = serialized->find(current);
    if (at == std::string::npos) {
        return Expect(false, "locate format version in fixture");
    }
    serialized->replace(at, current.size(), future);
    serialized->append("# future-extension=preserve-exactly\r\n");
    const std::string originalBytes = *serialized;
    WriteFile(locations.settingsFile, originalBytes);

    opa::domain::AppSettings replacement;
    replacement.password = "replacement";
    const auto saved = store.save(replacement);
    return Expect(!saved.has_value(), "reject saving over a future format") &&
        Expect(
            saved.error().code == opa::application::ErrorCode::InvalidSettings,
            "future format save returns InvalidSettings") &&
        Expect(
            saved.error().diagnostic == "settings_format_newer",
            "future format save has stable diagnostic") &&
        Expect(
            ReadFile(locations.settingsFile) == originalBytes,
            "future settings remain byte-for-byte unchanged");
}

bool TestKnownDataRemovalNeverDeletesUnknownFiles() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());
    WriteFile(locations.settingsFile, "known-settings");
    WriteFile(locations.statusFile, "known-status");
    WriteFile(locations.migrationMarkerFile, "");
    WriteFile(locations.plaintextRiskAcknowledgementFile, "");
    const auto accessibilityHistory =
        locations.supportDirectory / "accessibility-authorization-history";
    WriteFile(accessibilityHistory, "");
    const auto unknown = locations.supportDirectory / "user-note.txt";
    WriteFile(unknown, "keep me");
    const auto symlinkTarget = temporary.path() / "outside.txt";
    WriteFile(symlinkTarget, "outside");
    const auto knownNameSymlink = locations.settingsFile.parent_path() /
        "settings.ini.backup";
    std::filesystem::create_symlink(symlinkTarget, knownNameSymlink);

    auto removed = opa::macos::RemoveKnownApplicationData(
        locations.supportDirectory,
        false);
    return Expect(removed.has_value(), "remove known application data") &&
        Expect(
            removed->removedKnownFiles == 5,
            "remove every known regular data file") &&
        Expect(
            removed->unknownEntries == 2,
            "report unknown regular and symlink entries") &&
        Expect(!std::filesystem::exists(locations.settingsFile), "remove settings") &&
        Expect(!std::filesystem::exists(locations.statusFile), "remove status") &&
        Expect(
            std::filesystem::exists(unknown) && ReadFile(unknown) == "keep me",
            "preserve unknown file") &&
        Expect(
            std::filesystem::is_symlink(knownNameSymlink),
            "preserve unknown symlink") &&
        Expect(ReadFile(symlinkTarget) == "outside", "never follow symlink") &&
        Expect(
            std::filesystem::is_directory(locations.supportDirectory),
            "retain directory while unknown entries remain");
}

bool TestRetainedDataRemainsUntouched() {
    TemporaryDirectory temporary;
    auto locations = Locations(temporary.path());
    WriteFile(locations.settingsFile, "known-settings");

    auto retained = opa::macos::RemoveKnownApplicationData(
        locations.supportDirectory,
        true);
    return Expect(retained.has_value(), "retain application data") &&
        Expect(retained->removedKnownFiles == 0, "retain removes nothing") &&
        Expect(retained->retainedKnownFiles == 1, "report retained known data") &&
        Expect(
            ReadFile(locations.settingsFile) == "known-settings",
            "retained settings remain unchanged");
}

bool TestLastResultStore() {
    TemporaryDirectory temporary;
    const auto locations = Locations(temporary.path());
    opa::macos::MacLastResultStore store(locations.statusFile);

    auto missing = store.read();
    bool ok = Expect(missing.has_value(), "read missing Last Result") &&
        Expect(missing->empty(), "missing Last Result is empty");
    ok = Expect(
             store.record("settings_saved").has_value(),
             "record Last Result") &&
        ok;
    auto loaded = store.read();
    ok = Expect(
             loaded.has_value() && *loaded == "settings_saved",
             "reload Last Result") &&
        Expect(
             ReadFile(locations.statusFile) == "settings_saved\n",
             "Last Result uses one trailing newline") &&
        ok;

    struct stat status {};
    ok = Expect(
             ::stat(locations.statusFile.c_str(), &status) == 0,
             "stat Last Result") &&
        Expect(
             (status.st_mode & 0777) == 0600,
             "Last Result mode is 0600") &&
        ok;
    ok = Expect(
             store.record("startup_repaired").has_value(),
             "atomically replace Last Result") &&
        Expect(
             !store.record("invalid result").has_value(),
             "reject invalid Last Result") &&
        Expect(
             store.read() == "startup_repaired",
             "invalid record preserves Last Result") &&
        ok;

    WriteFile(locations.statusFile, "invalid result\n");
    ok = Expect(
             !store.read().has_value(),
             "reject invalid persisted Last Result") &&
        ok;
    WriteFile(locations.statusFile, "settings_saved\n\n");
    ok = Expect(
             !store.read().has_value(),
             "reject Last Result with multiple trailing newlines") &&
        ok;
    return ok;
}

bool TestUiSmokeRootRequiresPrivateTemporaryDirectory() {
    TemporaryDirectory temporary;
    if (temporary.path().empty()) {
        return Expect(false, "create UI smoke temporary directory");
    }

    const std::string path = temporary.path().string();
    const auto accepted = opa::macos::EvaluateMacUiSmokeTestRoot(path.c_str());
    bool ok = Expect(
        accepted.state == opa::macos::MacUiSmokeTestState::Active,
        "accept private UI smoke root below temporary directory");
    ok = Expect(
             accepted.root == std::filesystem::weakly_canonical(temporary.path()),
             "canonicalize accepted UI smoke root") &&
        ok;
    const int acceptedDescriptor =
        opa::macos::OpenMacUiSmokeTestRootDirectory(accepted);
    ok = Expect(
             acceptedDescriptor >= 0,
             "open accepted UI smoke root without following links") &&
        ok;
    if (acceptedDescriptor >= 0) {
        static_cast<void>(::close(acceptedDescriptor));
    }

    const char* previousTemporary = std::getenv("TMPDIR");
    const std::string previousTemporaryValue =
        previousTemporary != nullptr ? previousTemporary : "";
    ::setenv("TMPDIR", "/tmp", 1);
    const auto environmentIndependent =
        opa::macos::EvaluateMacUiSmokeTestRoot(path.c_str());
    if (previousTemporary != nullptr) {
        ::setenv("TMPDIR", previousTemporaryValue.c_str(), 1);
    } else {
        ::unsetenv("TMPDIR");
    }
    ok = Expect(
             environmentIndependent.state ==
                 opa::macos::MacUiSmokeTestState::Active,
             "anchor UI smoke root independently of TMPDIR") &&
        ok;

    const auto replacement = temporary.path().string() + ".original";
    if (::rename(temporary.path().c_str(), replacement.c_str()) != 0 ||
        ::mkdir(temporary.path().c_str(), 0700) != 0) {
        return Expect(false, "replace UI smoke root for identity test");
    }
    ok = Expect(
             !opa::macos::IsMacUiSmokeTestRootStillValid(accepted),
             "reject a replaced UI smoke root with a new inode") &&
        ok;
    ok = Expect(
             opa::macos::OpenMacUiSmokeTestRootDirectory(accepted) < 0,
             "refuse an fd lease after UI smoke root replacement") &&
        ok;
    std::filesystem::remove_all(temporary.path());
    if (::rename(replacement.c_str(), temporary.path().c_str()) != 0) {
        return Expect(false, "restore UI smoke root after identity test");
    }

    ::chmod(temporary.path().c_str(), 0755);
    const auto broad = opa::macos::EvaluateMacUiSmokeTestRoot(path.c_str());
    ok = Expect(
             broad.state == opa::macos::MacUiSmokeTestState::Invalid,
             "mark group-readable UI smoke root invalid") &&
        ok;
    ::chmod(temporary.path().c_str(), 0700);

    const auto outside = opa::macos::EvaluateMacUiSmokeTestRoot("/");
    ok = Expect(
             outside.state == opa::macos::MacUiSmokeTestState::Invalid,
             "mark UI smoke root outside temporary directory invalid") &&
        ok;
    const auto disabled = opa::macos::EvaluateMacUiSmokeTestRoot(nullptr);
    ok = Expect(
             disabled.state == opa::macos::MacUiSmokeTestState::Disabled,
             "leave UI smoke disabled when no root was requested") &&
        ok;
    const auto empty = opa::macos::EvaluateMacUiSmokeTestRoot("");
    ok = Expect(
             empty.state == opa::macos::MacUiSmokeTestState::Invalid,
             "mark an explicitly empty UI smoke root invalid") &&
        ok;
    return ok;
}

}  // namespace

int main() {
    bool ok = true;
    ok = TestMissingAccessibilityAuthorizationHistoryIsFirstAuthorization() &&
        ok;
    ok = TestAccessibilityAuthorizationHistoryCanBeRecorded() && ok;
    ok = TestAccessibilityAuthorizationHistoryIsIdempotent() && ok;
    ok =
        TestExistingAccessibilityAuthorizationHistoryAvoidsResynchronization() &&
        ok;
    ok = TestSettingsResetPreservesAccessibilityAuthorizationHistory() && ok;
    ok = TestDeletingAppDataClearsAccessibilityAuthorizationHistory() && ok;
    ok = TestInvalidAccessibilityAuthorizationHistoryIsRejected() && ok;
    ok = TestAccessibilityAuthorizationHistorySymlinkIsRejected() && ok;
    ok = TestAccessibilityAuthorizationHistoryWriteFailureIsDiagnosable() &&
        ok;
    ok = TestAccessibilityGuidanceUsesCurrentAuthorizationAndHistory() && ok;
    ok = TestOnlyFirstAuthorizationMayRequestSystemPrompt() && ok;
    ok = TestHistoryWriteFailureDoesNotOverrideCurrentAuthorization() && ok;
    ok = TestInitialAuthorizationSuccessRecordsHistoryImmediately() && ok;
    ok = TestHistoryFileSyncFailureDoesNotOverrideCurrentAuthorization() && ok;
    ok = TestHistoryParentSyncFailureDoesNotOverrideCurrentAuthorization() && ok;
    ok = TestRecoveredHistoryReadErrorClears() && ok;
    ok = TestHistoryWriteErrorPersistsUntilSuccessfulRecord() && ok;
    ok = TestLegacyApplicationSettingsMigrateOnceAndRemainAuthoritative() && ok;
    ok = TestInvalidLegacyApplicationSettingsDoNotCreateTarget() && ok;
    ok = TestPlaintextRiskAcknowledgementIsPrivateAndIdempotent() && ok;
    ok = TestSettingsLoadDerivesPlaintextRiskFromIndependentMarker() && ok;
    ok = TestSavePreservesFutureSettingsFormatByteForByte() && ok;
    ok = TestKnownDataRemovalNeverDeletesUnknownFiles() && ok;
    ok = TestRetainedDataRemainsUntouched() && ok;
    ok = TestLastResultStore() && ok;
    ok = TestUiSmokeRootRequiresPrivateTemporaryDirectory() && ok;
    if (ok) {
        std::cout << "macOS settings tests passed\n";
        return 0;
    }
    return 1;
}
