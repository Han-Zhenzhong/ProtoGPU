#pragma once

#include "gpusim/units.h"

#include <optional>

namespace gpusim::instruction_families::shfl {

std::optional<Diagnostic> validate_shfl_uop(const MicroOp& uop, const WarpState& warp);

} // namespace gpusim::instruction_families::shfl
