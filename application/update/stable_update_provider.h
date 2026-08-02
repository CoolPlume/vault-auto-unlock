#pragma once

#include "application/error.h"

#include <expected>
#include <stop_token>
#include <string>
#include <string_view>

namespace opa::application
{

enum class StableUpdateStatus
{
    Disabled,
    UpToDate,
    UpdateAvailable,
};

// This contract intentionally exposes only release metadata and a page URI.
// It has no asset URL, download, execution, or installation capability.
struct StableUpdateResult
{
    StableUpdateStatus status = StableUpdateStatus::Disabled;
    std::string semanticVersion;
    std::string publishDate;
    std::string releasePageUri;

    [[nodiscard]] bool operator==(const StableUpdateResult&) const noexcept =
        default;
};

class StableUpdateProvider
{
  public:
    virtual ~StableUpdateProvider() = default;

    [[nodiscard]] virtual std::expected<StableUpdateResult, Error> check(
        std::string_view currentSemanticVersion,
        std::stop_token stopToken = {}) = 0;
};

// The provider shipped by the initial offline release. It performs no network request.
class DisabledStableUpdateProvider final : public StableUpdateProvider
{
  public:
    [[nodiscard]] std::expected<StableUpdateResult, Error> check(
        std::string_view currentSemanticVersion,
        std::stop_token stopToken = {}) override;
};

} // namespace opa::application
