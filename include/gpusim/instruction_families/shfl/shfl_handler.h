#pragma once

#include "gpusim/units.h"

namespace gpusim::instruction_families::shfl {

StepResult run_shfl_uop(const MicroOp& uop, WarpState& warp, ObsControl& obs);

} // namespace gpusim::instruction_families::shfl
