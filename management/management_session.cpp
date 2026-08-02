#include "management/management_session.h"

#include "application/results/last_result_code.h"

#include <utility>

namespace opa::management
{

ManagementSession::ManagementSession(
    opa::application::SettingsStore& settingsStore,
    opa::application::StartupRegistration& startupRegistration,
    opa::application::LastResultStore* lastResultStore) noexcept
    : startupRegistration_(startupRegistration),
      application_(settingsStore, startupRegistration, lastResultStore)
{
}

ManagementSession::ManagementSession(
    opa::application::SettingsStore& settingsStore,
    opa::application::StartupRegistration& startupRegistration,
    application::UnlockObserver& unlockObserver,
    opa::application::LastResultStore* lastResultStore) noexcept
    : startupRegistration_(startupRegistration),
      application_(settingsStore, startupRegistration, unlockObserver, lastResultStore)
{
}

ManagementSession::ManagementSession(
    opa::application::SettingsStore& settingsStore,
    opa::application::StartupRegistration& startupRegistration,
    application::UnlockPlatform& unlockPlatform,
    application::OperationGate& operationGate, application::MonotonicClock& clock,
    opa::application::LastResultStore* lastResultStore) noexcept
    : startupRegistration_(startupRegistration),
      application_(settingsStore, startupRegistration, unlockPlatform, operationGate,
                   clock, lastResultStore)
{
}

ManagementSession::ManagementSession(
    opa::application::SettingsStore& settingsStore,
    opa::application::StartupRegistration& startupRegistration,
    application::UnlockObserver& unlockObserver,
    application::UnlockAttemptRunner& unlockAttemptRunner,
    ManagementOperationHost& operationHost,
    opa::application::LastResultStore* lastResultStore) noexcept
    : startupRegistration_(startupRegistration),
      application_(settingsStore, startupRegistration, unlockObserver,
                   unlockAttemptRunner, lastResultStore),
      operationHost_(&operationHost)
{
}

ManagementSession::ManagementSession(
    opa::application::SettingsStore& settingsStore,
    opa::application::StartupRegistration& startupRegistration,
    application::UnlockPlatform& unlockPlatform,
    application::OperationGate& operationGate, application::MonotonicClock& clock,
    ManagementOperationHost& operationHost,
    opa::application::LastResultStore* lastResultStore) noexcept
    : startupRegistration_(startupRegistration),
      application_(settingsStore, startupRegistration, unlockPlatform, operationGate,
                   clock, lastResultStore),
      operationHost_(&operationHost)
{
}

ManagementSession::~ManagementSession()
{
    shutdownOperations();
    lifetime_.reset();
}

const ManagementPresentationState& ManagementSession::state() const noexcept
{
    return presentation_.state();
}

ManagementViewState ManagementSession::viewState() const noexcept
{
    const ManagementPresentationState& source = state();
    ManagementViewState result;
    result.presentation = presentation();
    result.draftPhase = source.draftPhase;
    result.settingsExist = source.settingsExist;
    result.settingsUsable = source.settingsUsable;
    result.savedCredentialPresent = !source.savedSettings.password.empty();
    result.draftCredentialPresent = !source.draftSettings.password.empty();
    result.dirty = source.dirty;
    result.draftValid = source.draftValid;
    result.startupInspected = source.startupInspected;
    result.startupAvailable = source.startupAvailable;
    result.startupDesired = source.startup.desired;
    result.startupPresent = source.startup.present;
    result.startupMatches = source.startup.matches;
    result.probeRunning = source.probeRunning;
    result.unlockRunning = source.unlockRunning;
    result.unlockCancelling = source.unlockCancelling;
    if (source.lastError)
    {
        result.lastError = source.lastError->code;
    }
    return result;
}

ManagementPresentation ManagementSession::presentation() const noexcept
{
    return presentation_.presentation();
}

ManagementPresentation ManagementSession::presentation(
    const int logicalWindowWidth) const noexcept
{
    return presentation_.presentation(logicalWindowWidth);
}

std::expected<application::ApplicationSnapshot, application::Error> ManagementSession::
    load()
{
    auto loaded = application_.loadSnapshot();
    if (!loaded)
    {
        presentation_.failSettings(loaded.error());
        static_cast<void>(
            recordLastResult(opa::application::LastResultCode(loaded.error().code)));
        return loaded;
    }
    presentation_.loadSettings(
        opa::application::StoredSettings{loaded->settings, loaded->settingsExist});
    if (loaded->startupError)
    {
        presentation_.startupFailed(*loaded->startupError);
    }
    else
    {
        presentation_.startupUpdated(loaded->startup);
    }
    static_cast<void>(loadLastResult());
    return loaded;
}

std::expected<opa::application::StartupState, application::Error> ManagementSession::
    refreshStartup()
{
    auto loaded = application_.loadSnapshot();
    if (!loaded)
    {
        presentation_.startupFailed(loaded.error());
        return std::unexpected(std::move(loaded.error()));
    }
    if (loaded->startupError)
    {
        application::Error error = std::move(*loaded->startupError);
        presentation_.startupFailed(error);
        return std::unexpected(std::move(error));
    }
    presentation_.startupUpdated(loaded->startup);
    return loaded->startup;
}

std::expected<std::string, application::Error> ManagementSession::loadLastResult()
{
    auto loaded = application_.readLastResult();
    if (loaded)
    {
        presentation_.lastResultUpdated(*loaded);
    }
    else
    {
        presentation_.lastResultFailed(loaded.error());
    }
    return loaded;
}

std::expected<void, application::Error> ManagementSession::recordLastResult(
    const std::string_view value)
{
    if (!opa::application::IsValidLastResult(value))
    {
        application::Error error{application::ErrorCode::Internal,
                                 "invalid_last_result"};
        presentation_.lastResultFailed(error);
        return std::unexpected(std::move(error));
    }
    auto recorded = application_.recordLastResult(value);
    if (!recorded)
    {
        presentation_.lastResultFailed(recorded.error());
        return recorded;
    }
    presentation_.lastResultUpdated(std::string(value));
    return {};
}

void ManagementSession::enter(const ManagementEntryIntent intent) noexcept
{
    presentation_.enter(intent);
}

void ManagementSession::selectDestination(
    const ManagementDestination destination) noexcept
{
    presentation_.selectDestination(destination);
}

bool ManagementSession::consumeFocusPasswordRequest() noexcept
{
    return presentation_.consumeFocusPasswordRequest();
}

void ManagementSession::loadSettings(const opa::application::StoredSettings& stored)
{
    presentation_.loadSettings(stored);
}

void ManagementSession::failSettings(application::Error error)
{
    presentation_.failSettings(std::move(error));
}

void ManagementSession::updateDraft(domain::AppSettings settings)
{
    presentation_.updateDraft(std::move(settings));
}

void ManagementSession::updatePresentationSettings(
    domain::WindowPlacement window,
    domain::SidebarPresentationPreference sidebar) noexcept
{
    presentation_.updatePresentationSettings(std::move(window), std::move(sidebar));
}

void ManagementSession::markDraftInvalid() noexcept
{
    presentation_.markDraftInvalid();
}

void ManagementSession::beginSaving() noexcept
{
    presentation_.beginSaving();
}

void ManagementSession::acknowledgeSaved() noexcept
{
    presentation_.acknowledgeSaved();
}

std::expected<application::SaveAndApplyResult, application::Error> ManagementSession::
    saveAndApply(const domain::AppSettings& settings)
{
    domain::AppSettings merged = settings;
    merged.window = state().currentWindowPlacement;
    merged.sidebarPresentation = state().currentSidebarPresentation;
    presentation_.beginSaving();
    auto saved = application_.saveAndApply(merged);
    if (!saved)
    {
        presentation_.updateDraft(std::move(merged));
        static_cast<void>(
            recordLastResult(opa::application::LastResultCode(saved.error().code)));
        return saved;
    }
    presentation_.settingsSaved(saved->settings, saved->startup);
    static_cast<void>(recordLastResult(
        saved->startupError
            ? opa::application::LastResultCode(saved->startupError->code)
            : std::string_view("settings_saved")));
    return saved;
}

std::expected<application::SaveAndApplyResult, application::Error>
ManagementSession::resetSettings()
{
    const domain::AppSettings previousDraft = state().draftSettings;
    const bool previousDraftValid = state().draftValid;
    presentation_.beginSaving();
    auto reset = application_.saveAndApply(domain::AppSettings{});
    if (!reset)
    {
        presentation_.updateDraft(previousDraft);
        if (!previousDraftValid)
        {
            presentation_.markDraftInvalid();
        }
        static_cast<void>(
            recordLastResult(opa::application::LastResultCode(reset.error().code)));
        return reset;
    }
    presentation_.settingsSaved(reset->settings, reset->startup);
    static_cast<void>(recordLastResult(
        reset->startupError
            ? opa::application::LastResultCode(reset->startupError->code)
            : std::string_view("settings_saved")));
    return reset;
}

std::expected<domain::AppSettings, application::Error> ManagementSession::saveSettings(
    const domain::AppSettings& settings)
{
    domain::AppSettings merged = settings;
    merged.window = state().currentWindowPlacement;
    merged.sidebarPresentation = state().currentSidebarPresentation;
    auto saved = application_.saveSettings(merged);
    if (saved)
    {
        presentation_.settingsSaved(*saved, state().startup);
    }
    return saved;
}

std::expected<void, application::Error> ManagementSession::savePresentationSettings(
    domain::WindowPlacement window, domain::SidebarPresentationPreference sidebar)
{
    sidebar = domain::NormalizeSidebarPresentationPreference(std::move(sidebar));
    presentation_.updatePresentationSettings(window, sidebar);
    if (!state().settingsUsable)
    {
        application::Error error = state().lastError.value_or(application::Error{
            application::ErrorCode::InvalidSettings, "settings_unusable", 0});
        return std::unexpected(std::move(error));
    }

    domain::AppSettings merged = state().savedSettings;
    merged.window = std::move(window);
    merged.sidebarPresentation = std::move(sidebar);
    auto saved = application_.saveSettings(merged);
    if (saved)
    {
        presentation_.presentationSettingsSaved(saved->window,
                                                saved->sidebarPresentation);
        return {};
    }
    return std::unexpected(std::move(saved.error()));
}

std::expected<opa::application::StartupState, application::Error> ManagementSession::
    repairStartup()
{
    auto repaired = application_.repairStartup();
    if (repaired)
    {
        presentation_.startupUpdated(*repaired);
    }
    static_cast<void>(recordLastResult(
        repaired ? std::string_view("startup_repaired")
                 : opa::application::LastResultCode(repaired.error().code)));
    return repaired;
}

void ManagementSession::openStartupSystemSettings()
{
    startupRegistration_.openSystemSettings();
}

void ManagementSession::accessibilityUpdated(
    const AccessibilityReadiness readiness) noexcept
{
    presentation_.accessibilityUpdated(readiness);
}

void ManagementSession::setEffectSink(ManagementEffectSink sink)
{
    effectSink_ = std::move(sink);
}

bool ManagementSession::startProbe()
{
    if (shutdownStarted_ || operationHost_ == nullptr || state().probeRunning ||
        state().unlockRunning)
    {
        return false;
    }

    const OperationGeneration generation = beginProbe();
    const std::weak_ptr<void> lifetime = lifetime_;
    operationHost_->startProbe(
        [this, lifetime](const std::stop_token stopToken) -> ProbeResult {
            if (lifetime.expired() || stopToken.stop_requested())
            {
                return std::unexpected(
                    application::Error{application::ErrorCode::Cancelled, {}, 0});
            }
            return application_.probe(stopToken);
        },
        [this, lifetime, generation](ProbeResult result) mutable {
            if (lifetime.expired())
            {
                return;
            }
            ProbeResult effectResult = result;
            if (!completeProbe(generation, std::move(result)))
            {
                return;
            }
            emit(ProbeCompletedEffect{std::move(effectResult)});
        });
    return true;
}

bool ManagementSession::startUnlock(ManagementUnlockRequest request)
{
    if (shutdownStarted_ || operationHost_ == nullptr || state().probeRunning ||
        state().unlockRunning)
    {
        return false;
    }

    const OperationGeneration generation = beginUnlock();
    const std::weak_ptr<void> lifetime = lifetime_;
    const std::optional<std::chrono::seconds> timeout = request.timeoutOverride;
    operationHost_->startUnlock(
        [this, lifetime, timeout](const std::stop_token stopToken) -> UnlockResult {
            if (lifetime.expired() || stopToken.stop_requested())
            {
                return std::unexpected(
                    application::Error{application::ErrorCode::Cancelled, {}, 0});
            }
            return application_.unlock(timeout, stopToken);
        },
        [this, lifetime, generation, request](UnlockResult result) mutable {
            if (lifetime.expired())
            {
                return;
            }
            UnlockResult effectResult = result;
            if (!completeUnlock(generation, std::move(result)))
            {
                return;
            }
            emit(UnlockCompletedEffect{request.origin, request.exitWhenComplete,
                                       std::move(effectResult)});
        });
    return true;
}

void ManagementSession::cancelUnlock() noexcept
{
    requestUnlockCancellation();
    if (operationHost_ != nullptr)
    {
        operationHost_->cancelUnlock();
    }
}

void ManagementSession::beginShutdown(
    ManagementOperationHost::ShutdownCompletion completion) noexcept
{
    if (shutdownStarted_)
    {
        return;
    }
    shutdownStarted_ = true;
    presentation_.cancelAll();
    effectSink_ = {};
    if (operationHost_ == nullptr)
    {
        if (completion)
        {
            completion();
        }
        return;
    }
    operationHost_->beginShutdown(std::move(completion));
}

void ManagementSession::shutdownOperations() noexcept
{
    beginShutdown({});
}

CloseDecision ManagementSession::decideClose(
    const bool directQuit, const std::optional<domain::ClosePreference> selected,
    const bool rememberSelection)
{
    if (directQuit)
    {
        return CloseDecision{CloseDisposition::Exit, std::nullopt};
    }

    domain::ClosePreference preference = domain::ClosePreference::Ask;
    if (state().settingsUsable && state().settingsExist)
    {
        preference = state().savedSettings.closePreference;
    }
    if (preference == domain::ClosePreference::Ask && !selected)
    {
        return CloseDecision{CloseDisposition::Ask, std::nullopt};
    }
    if (selected)
    {
        preference = *selected;
        if (rememberSelection && state().settingsUsable)
        {
            domain::AppSettings settings = state().savedSettings;
            settings.closePreference = preference;
            settings.window = state().currentWindowPlacement;
            settings.sidebarPresentation = state().currentSidebarPresentation;
            auto saved = application_.saveSettings(settings);
            if (!saved)
            {
                return CloseDecision{preference == domain::ClosePreference::Resident
                                         ? CloseDisposition::Resident
                                         : CloseDisposition::Exit,
                                      std::move(saved.error())};
            }
            presentation_.closePreferenceSaved(preference);
        }
    }
    return CloseDecision{preference == domain::ClosePreference::Resident
                             ? CloseDisposition::Resident
                             : CloseDisposition::Exit,
                         std::nullopt};
}

void ManagementSession::discardDraft() noexcept
{
    presentation_.updateDraft(state().savedSettings);
}

OperationGeneration ManagementSession::beginProbe() noexcept
{
    return presentation_.beginProbe();
}

std::expected<domain::UnlockObservation, application::Error> ManagementSession::probe(
    const std::stop_token stopToken)
{
    return application_.probe(stopToken);
}

bool ManagementSession::completeProbe(
    const OperationGeneration generation,
    std::expected<domain::UnlockObservation, application::Error> result)
{
    const std::string_view status =
        result ? opa::application::LastResultCode(*result)
               : opa::application::LastResultCode(result.error().code);
    if (!presentation_.completeProbe(generation, std::move(result)))
    {
        return false;
    }
    static_cast<void>(recordLastResult(status));
    return true;
}

OperationGeneration ManagementSession::beginUnlock() noexcept
{
    return presentation_.beginUnlock();
}

void ManagementSession::requestUnlockCancellation() noexcept
{
    presentation_.requestUnlockCancellation();
}

std::expected<domain::UnlockOutcome, application::Error> ManagementSession::unlock(
    const std::optional<std::chrono::seconds> timeoutOverride,
    const std::stop_token stopToken)
{
    return application_.unlock(timeoutOverride, stopToken);
}

bool ManagementSession::completeUnlock(
    const OperationGeneration generation,
    std::expected<domain::UnlockOutcome, application::Error> result)
{
    const std::string_view status =
        result ? opa::application::LastResultCode(*result)
               : opa::application::LastResultCode(result.error().code);
    if (!presentation_.completeUnlock(generation, std::move(result)))
    {
        return false;
    }
    static_cast<void>(recordLastResult(status));
    return true;
}

void ManagementSession::cancelAll() noexcept
{
    presentation_.cancelAll();
    if (operationHost_ != nullptr)
    {
        operationHost_->cancelAll();
    }
}

void ManagementSession::emit(ManagementEffect effect)
{
    if (effectSink_)
    {
        effectSink_(std::move(effect));
    }
}

} // namespace opa::management
