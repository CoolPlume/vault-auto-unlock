#include "app/windows/frontend_bridge_windows.h"

#include "app/windows/application_runtime_windows.h"

#include <chrono>
#include <utility>

namespace opa::windows
{

namespace
{

[[nodiscard]] application::Error ManagementUnavailable()
{
    return {application::ErrorCode::Internal, "management_unavailable"};
}

} // namespace

WindowsFrontendBridge::WindowsFrontendBridge(
    std::shared_ptr<WindowsApplicationRuntime> applicationRuntime)
    : runtime_(std::move(applicationRuntime))
{
}

WindowsFrontendBridge::~WindowsFrontendBridge()
{
    disconnect();
}

void WindowsFrontendBridge::connect(StateSink sink)
{
    stateSink_ = std::move(sink);
    if (!runtime_)
    {
        return;
    }
    if (viewEffectSinkToken_)
    {
        runtime_->detachViewEffectSink(*viewEffectSinkToken_);
        viewEffectSinkToken_.reset();
    }
    const std::weak_ptr<WindowsFrontendBridge> lifetime = weak_from_this();
    viewEffectSinkToken_ = runtime_->attachViewEffectSink(
        [lifetime](management::ManagementEffect effect) mutable {
            if (const std::shared_ptr<WindowsFrontendBridge> self = lifetime.lock())
            {
                self->notifyStateChanged(std::move(effect));
            }
        });
}

void WindowsFrontendBridge::loadAndStart(const EntryIntent intent)
{
    if (!runtime_)
    {
        return;
    }
    runtime_->enter(intent);
    notifyStateChanged();
}

management::ManagementViewState WindowsFrontendBridge::viewState(
    const int logicalWindowWidth) const noexcept
{
    if (!runtime_)
    {
        return {};
    }
    management::ManagementViewState state = runtime_->session().viewState();
    state.presentation = runtime_->session().presentation(logicalWindowWidth);
    return state;
}

WindowsFrontendBridge::SurfaceSnapshot WindowsFrontendBridge::surfaceState(
    const int logicalWindowWidth) const noexcept
{
    SurfaceSnapshot result;
    if (!runtime_)
    {
        return result;
    }
    const management::ManagementPresentationState& state = runtime_->session().state();
    result.view = runtime_->session().viewState();
    result.view.presentation = runtime_->session().presentation(logicalWindowWidth);
    result.savedLoginUnlock = state.savedSettings.loginUnlock;
    result.savedResidentStartup = state.savedSettings.residentStartup;
    result.draftLoginUnlock = state.draftSettings.loginUnlock;
    result.draftResidentStartup = state.draftSettings.residentStartup;
    result.draftLoginDelaySeconds = state.draftSettings.loginDelaySeconds;
    result.draftUnlockTimeoutSeconds = state.draftSettings.unlockTimeoutSeconds;
    result.draftClosePreference = state.draftSettings.closePreference;
    result.draftValidation = domain::ValidateDraft(state.draftSettings);
    result.startup = state.startup;
    result.lastObservation = state.lastObservation;
    result.lastUnlockOutcome = state.lastUnlockOutcome;
    result.lastError = state.lastError;
    result.lastResult = state.lastResult;
    result.lastResultError = state.lastResultError;
    return result;
}

std::string WindowsFrontendBridge::credentialForEditing() const
{
    return runtime_ ? runtime_->session().state().draftSettings.password
                    : std::string{};
}

bool WindowsFrontendBridge::consumeFocusPasswordRequest() noexcept
{
    return runtime_ && runtime_->session().consumeFocusPasswordRequest();
}

void WindowsFrontendBridge::selectDestination(
    const management::ManagementDestination destination)
{
    if (!runtime_)
    {
        return;
    }
    runtime_->session().selectDestination(destination);
    notifyStateChanged();
}

void WindowsFrontendBridge::updateDraft(WindowsFrontendSettingsDraft input,
                                        const bool inputValid)
{
    if (!runtime_)
    {
        return;
    }
    domain::AppSettings draft = runtime_->session().state().draftSettings;
    draft.password = std::move(input.password);
    draft.loginUnlock = input.loginUnlock;
    draft.residentStartup = input.residentStartup;
    draft.loginDelaySeconds = input.loginDelaySeconds;
    draft.unlockTimeoutSeconds = input.unlockTimeoutSeconds;
    draft.closePreference = input.closePreference;
    runtime_->session().updateDraft(std::move(draft));
    if (!inputValid)
    {
        runtime_->session().markDraftInvalid();
    }
    notifyStateChanged();
}

void WindowsFrontendBridge::acknowledgePlaintextRisk() noexcept
{
    if (!runtime_)
    {
        return;
    }
    domain::AppSettings draft = runtime_->session().state().draftSettings;
    draft.plaintextRiskAcknowledged = true;
    runtime_->session().updateDraft(std::move(draft));
    notifyStateChanged();
}

std::expected<application::SaveAndApplyResult, application::Error>
WindowsFrontendBridge::saveAndApply()
{
    if (!runtime_)
    {
        return std::unexpected(ManagementUnavailable());
    }
    auto result =
        runtime_->session().saveAndApply(runtime_->session().state().draftSettings);
    notifyStateChanged();
    return result;
}

void WindowsFrontendBridge::discardDraft() noexcept
{
    if (!runtime_)
    {
        return;
    }
    runtime_->session().discardDraft();
    notifyStateChanged();
}

void WindowsFrontendBridge::acknowledgeSaved() noexcept
{
    if (!runtime_)
    {
        return;
    }
    runtime_->session().acknowledgeSaved();
    notifyStateChanged();
}

std::expected<application::ApplicationSnapshot, application::Error>
WindowsFrontendBridge::reload()
{
    if (!runtime_)
    {
        return std::unexpected(ManagementUnavailable());
    }
    auto result = runtime_->session().load();
    notifyStateChanged();
    return result;
}

std::expected<application::SaveAndApplyResult, application::Error>
WindowsFrontendBridge::reset()
{
    if (!runtime_)
    {
        return std::unexpected(ManagementUnavailable());
    }
    auto result = runtime_->session().resetSettings();
    notifyStateChanged();
    return result;
}

bool WindowsFrontendBridge::refresh()
{
    if (!runtime_)
    {
        return false;
    }
    static_cast<void>(runtime_->session().refreshStartup());
    const bool started = runtime_->session().startProbe();
    notifyStateChanged();
    return started;
}

bool WindowsFrontendBridge::startProbe()
{
    if (!runtime_)
    {
        return false;
    }
    const bool started = runtime_->session().startProbe();
    notifyStateChanged();
    return started;
}

bool WindowsFrontendBridge::startManualUnlock()
{
    if (!runtime_)
    {
        return false;
    }
    const management::ManagementPresentationState& state = runtime_->session().state();
    if (state.dirty || !state.settingsUsable || !state.settingsExist ||
        state.savedSettings.password.empty())
    {
        return false;
    }
    management::ManagementUnlockRequest request;
    request.origin = management::ManagementUnlockOrigin::ManagementWindow;
    request.timeoutOverride =
        std::chrono::seconds(state.savedSettings.unlockTimeoutSeconds);
    const bool started = runtime_->session().startUnlock(std::move(request));
    notifyStateChanged();
    return started;
}

void WindowsFrontendBridge::cancelUnlock() noexcept
{
    if (!runtime_)
    {
        return;
    }
    runtime_->session().cancelUnlock();
    notifyStateChanged();
}

std::expected<application::StartupState, application::Error>
WindowsFrontendBridge::repairStartup()
{
    if (!runtime_)
    {
        return std::unexpected(ManagementUnavailable());
    }
    auto result = runtime_->session().repairStartup();
    notifyStateChanged();
    return result;
}

void WindowsFrontendBridge::openStartupSystemSettings()
{
    if (runtime_)
    {
        runtime_->session().openStartupSystemSettings();
    }
}

void WindowsFrontendBridge::updateSidebarPreference(
    domain::SidebarPresentationPreference preference)
{
    if (!runtime_)
    {
        return;
    }
    const domain::WindowPlacement placement =
        runtime_->session().state().currentWindowPlacement;
    runtime_->session().updatePresentationSettings(placement, std::move(preference));
    notifyStateChanged();
}

bool WindowsFrontendBridge::saveCurrentPresentationSettings()
{
    if (!runtime_)
    {
        return false;
    }
    const management::ManagementPresentationState& state = runtime_->session().state();
    const bool saved =
        runtime_->session()
            .savePresentationSettings(state.currentWindowPlacement,
                                      state.currentSidebarPresentation)
            .has_value();
    notifyStateChanged();
    return saved;
}

domain::WindowPlacement WindowsFrontendBridge::windowPlacement() const noexcept
{
    return runtime_ ? runtime_->session().state().currentWindowPlacement
                    : domain::WindowPlacement{};
}

void WindowsFrontendBridge::updateWindowPlacement(
    domain::WindowPlacement placement) noexcept
{
    if (!runtime_)
    {
        return;
    }
    runtime_->session().updatePresentationSettings(
        std::move(placement), runtime_->session().state().currentSidebarPresentation);
}

management::CloseDecision WindowsFrontendBridge::decideClose(
    const bool directQuit, const std::optional<domain::ClosePreference> selected,
    const bool rememberSelection)
{
    if (!runtime_)
    {
        return {management::CloseDisposition::Exit, std::nullopt};
    }
    return runtime_->session().decideClose(directQuit, selected, rememberSelection);
}

void WindowsFrontendBridge::disconnect() noexcept
{
    stateSink_ = {};
    if (runtime_ && viewEffectSinkToken_)
    {
        runtime_->detachViewEffectSink(*viewEffectSinkToken_);
        viewEffectSinkToken_.reset();
    }
    runtime_.reset();
}

void WindowsFrontendBridge::notifyStateChanged(
    std::optional<management::ManagementEffect> effect) noexcept
{
    if (!stateSink_)
    {
        return;
    }
    try
    {
        stateSink_(std::move(effect));
    }
    catch (...)
    {
    }
}

} // namespace opa::windows
