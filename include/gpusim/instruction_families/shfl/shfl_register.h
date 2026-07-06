#pragma once

#include "gpusim/uop_registry.h"

namespace gpusim::instruction_families::shfl {

bool register_shfl_family(UopHandlerRegistry& registry);

} // namespace gpusim::instruction_families::shfl
