#pragma once

#include "application/capabilities.h"

namespace opa::macos {

class MacOperationGate final : public application::OperationGate {
public:
    [[nodiscard]] std::expected<application::LeaseAttempt, application::Error>
    tryAcquire() override;
};

}  // namespace opa::macos
