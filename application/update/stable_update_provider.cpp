#include "application/update/stable_update_provider.h"

namespace opa::application
{

std::expected<StableUpdateResult, Error> DisabledStableUpdateProvider::check(
    const std::string_view currentSemanticVersion,
    const std::stop_token stopToken)
{
    static_cast<void>(currentSemanticVersion);
    if (stopToken.stop_requested())
    {
        return std::unexpected(Error{ErrorCode::Cancelled, {}, 0});
    }
    return StableUpdateResult{};
}

} // namespace opa::application
