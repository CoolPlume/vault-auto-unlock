#pragma once

#include "application/error.h"

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>

namespace opa::application
{

// Last Result is deliberately a small, non-sensitive stable code.  Platform
// adapters may persist it, but they must never turn it into a log stream.
inline constexpr std::size_t kMaximumLastResultBytes = 256;

[[nodiscard]] inline bool IsValidLastResult(const std::string_view value) noexcept
{
    if (value.empty() || value.size() > kMaximumLastResultBytes)
    {
        return false;
    }
    for (const char rawCharacter : value)
    {
        const auto character = static_cast<unsigned char>(rawCharacter);
        // Stable result codes are ASCII and single-line by contract.  This
        // keeps persisted values safe to display and prevents accidental
        // diagnostic/log content from entering the result store.
        if (character < 0x21U || character > 0x7eU)
        {
            return false;
        }
    }
    return true;
}

class LastResultStore
{
  public:
    virtual ~LastResultStore() = default;

    // An empty value means that no Last Result has been recorded yet. Every
    // non-empty value must satisfy IsValidLastResult().
    [[nodiscard]] virtual std::expected<std::string, Error> read() = 0;

    [[nodiscard]] virtual std::expected<void, Error> record(std::string_view value) = 0;
};

} // namespace opa::application
