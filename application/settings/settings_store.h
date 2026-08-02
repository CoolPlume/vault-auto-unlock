#pragma once

#include "application/error.h"
#include "domain/settings.h"

#include <expected>

namespace opa::application
{

struct StoredSettings
{
    domain::AppSettings value;
    bool exists = false;
};

class SettingsStore
{
  public:
    virtual ~SettingsStore() = default;

    [[nodiscard]] virtual std::expected<StoredSettings, Error> load() = 0;

    [[nodiscard]] virtual std::expected<void, Error> save(
        const domain::AppSettings& settings) = 0;
};

} // namespace opa::application
