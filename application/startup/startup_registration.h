#pragma once

#include "application/error.h"

#include <expected>
#include <string>

namespace opa::application
{

struct StartupState
{
    bool desired = false;
    bool present = false;
    bool matches = false;
    std::string diagnostic;
};

class StartupRegistration
{
  public:
    virtual ~StartupRegistration() = default;

    [[nodiscard]] virtual std::expected<StartupState, Error> inspect(bool desired) = 0;

    [[nodiscard]] virtual std::expected<StartupState, Error> apply(bool desired) = 0;

    virtual void openSystemSettings()
    {
    }
};

} // namespace opa::application
