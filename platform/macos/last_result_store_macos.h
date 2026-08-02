#pragma once

#include "application/results/last_result_store.h"

#include <filesystem>

namespace opa::macos {

class MacLastResultStore final
    : public opa::application::LastResultStore {
public:
    MacLastResultStore();
    explicit MacLastResultStore(std::filesystem::path path);

    [[nodiscard]] std::expected<std::string, application::Error>
    read() override;

    [[nodiscard]] std::expected<void, application::Error> record(
        std::string_view value) override;

private:
    std::filesystem::path path_;
};

}  // namespace opa::macos
