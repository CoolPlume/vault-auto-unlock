#pragma once

#include "application/error.h"

#include <optional>

namespace opa::management
{

enum class CloseDisposition
{
    Ask,
    Exit,
    Resident,
};

struct CloseDecision
{
    CloseDisposition disposition = CloseDisposition::Ask;
    std::optional<application::Error> rememberError;
};

} // namespace opa::management
