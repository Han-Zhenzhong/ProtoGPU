#include "gpusim/instruction_families/shfl/shfl_validator.h"

namespace gpusim::instruction_families::shfl {

namespace {

static bool has_flag(const std::vector<std::string>& flags, const char* name) {
  for (const auto& f : flags) {
    if (f == name) return true;
  }
  return false;
}

} // namespace

std::optional<Diagnostic> validate_shfl_uop(const MicroOp& uop, const WarpState& warp) {
  if (uop.outputs.size() != 1 || uop.inputs.size() != 4) {
    return Diagnostic{ "units.exec.shfl", "E_SHFL_ARITY", "SHFL expects 4 in, 1 out", std::nullopt, std::nullopt, std::nullopt };
  }

  const bool do_down = has_flag(uop.attrs.flags, "down");
  const bool do_idx = has_flag(uop.attrs.flags, "idx");
  if (static_cast<int>(do_down) + static_cast<int>(do_idx) != 1) {
    return Diagnostic{ "units.exec.shfl", "E_SHFL_MODE", "SHFL requires exactly one of .down or .idx", std::nullopt, std::nullopt, std::nullopt };
  }

  if (warp.active.width == 0 || warp.active.width > 32) {
    return Diagnostic{ "units.exec.shfl", "E_SHFL_LANE_RANGE", "invalid warp_size for SHFL", std::nullopt, std::nullopt, std::nullopt };
  }

  if (uop.outputs[0].kind != OperandKind::Reg) {
    return Diagnostic{ "units.exec.shfl", "E_SHFL_TYPE", "SHFL output must be a register", std::nullopt, std::nullopt, std::nullopt };
  }

  return std::nullopt;
}

} // namespace gpusim::instruction_families::shfl
