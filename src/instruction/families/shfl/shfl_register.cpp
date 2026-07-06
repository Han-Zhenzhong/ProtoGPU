#include "gpusim/instruction_families/shfl/shfl_register.h"

#include "gpusim/instruction_families/shfl/shfl_handler.h"

namespace gpusim::instruction_families::shfl {

bool register_shfl_family(UopHandlerRegistry& registry) {
  UopHandlerMetadata meta;
  meta.display_name = "SHFL";
  meta.category = "exec";
  return registry.register_handler(
      UopKey{MicroOpKind::Exec, "SHFL"},
      [](const MicroOp& uop, WarpState& warp, ObsControl& obs) {
        return run_shfl_uop(uop, warp, obs);
      },
      std::move(meta));
}

} // namespace gpusim::instruction_families::shfl
