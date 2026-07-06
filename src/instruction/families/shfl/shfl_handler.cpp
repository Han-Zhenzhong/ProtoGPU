#include "gpusim/instruction_families/shfl/shfl_handler.h"

#include "gpusim/instruction_families/shfl/shfl_validator.h"

#include <cstdint>
#include <optional>

namespace gpusim::instruction_families::shfl {

namespace {

static std::size_t reg_lane_index(std::size_t reg, std::uint32_t lane, std::uint32_t warp_size) {
  return reg * static_cast<std::size_t>(warp_size) + static_cast<std::size_t>(lane);
}

static std::uint64_t read_reg_lane(const Operand& o, const WarpState& warp, std::uint32_t lane) {
  if (o.kind != OperandKind::Reg) return 0;
  const auto warp_size = warp.active.width;
  if (warp_size == 0 || lane >= warp_size) return 0;

  const auto reg = (o.reg_id < 0) ? 0u : static_cast<std::size_t>(o.reg_id);
  if (o.type == ValueType::U64 || o.type == ValueType::S64) {
    const auto idx = reg_lane_index(reg, lane, warp_size);
    return idx < warp.r_u64.size() ? warp.r_u64[idx] : 0;
  }
  const auto idx = reg_lane_index(reg, lane, warp_size);
  return idx < warp.r_u32.size() ? static_cast<std::uint64_t>(warp.r_u32[idx]) : 0;
}

static void write_reg_lane(const Operand& o, WarpState& warp, std::uint32_t lane, std::uint64_t v) {
  if (o.kind != OperandKind::Reg) return;
  const auto warp_size = warp.active.width;
  if (warp_size == 0 || lane >= warp_size) return;

  const auto reg = (o.reg_id < 0) ? 0u : static_cast<std::size_t>(o.reg_id);
  if (o.type == ValueType::U64 || o.type == ValueType::S64) {
    const auto idx = reg_lane_index(reg, lane, warp_size);
    if (idx >= warp.r_u64.size()) warp.r_u64.resize(idx + 1);
    warp.r_u64[idx] = v;
    return;
  }

  const auto idx = reg_lane_index(reg, lane, warp_size);
  if (idx >= warp.r_u32.size()) warp.r_u32.resize(idx + 1);
  warp.r_u32[idx] = static_cast<std::uint32_t>(v);
}

static std::optional<std::uint64_t> read_special_u32(const std::string& name,
                                                     const WarpState& warp,
                                                     std::uint32_t lane) {
  const auto bx = warp.launch.block_dim.x;
  const auto by = warp.launch.block_dim.y;
  const auto bz = warp.launch.block_dim.z;
  if (bx == 0 || by == 0 || bz == 0) return 0u;

  const std::uint64_t thread_linear = static_cast<std::uint64_t>(warp.lane_base_thread_linear) + lane;
  const std::uint64_t bx64 = bx;
  const std::uint64_t by64 = by;
  const std::uint64_t bxy64 = bx64 * by64;

  const std::uint32_t tid_x = static_cast<std::uint32_t>(thread_linear % bx64);
  const std::uint32_t tid_y = static_cast<std::uint32_t>((thread_linear / bx64) % by64);
  const std::uint32_t tid_z = static_cast<std::uint32_t>(thread_linear / (bxy64 == 0 ? 1 : bxy64));

  if (name == "tid.x") return tid_x;
  if (name == "tid.y") return tid_y;
  if (name == "tid.z") return tid_z;

  if (name == "ntid.x") return warp.launch.block_dim.x;
  if (name == "ntid.y") return warp.launch.block_dim.y;
  if (name == "ntid.z") return warp.launch.block_dim.z;

  if (name == "ctaid.x") return warp.ctaid.x;
  if (name == "ctaid.y") return warp.ctaid.y;
  if (name == "ctaid.z") return warp.ctaid.z;

  if (name == "nctaid.x") return warp.launch.grid_dim.x;
  if (name == "nctaid.y") return warp.launch.grid_dim.y;
  if (name == "nctaid.z") return warp.launch.grid_dim.z;

  if (name == "laneid") return lane;
  if (name == "warpid") return warp.warpid;

  return std::nullopt;
}

static std::optional<std::uint64_t> read_operand_lane(const Operand& o,
                                                      const WarpState& warp,
                                                      std::uint32_t lane) {
  if (o.kind == OperandKind::Imm) return static_cast<std::uint64_t>(o.imm_i64);
  if (o.kind == OperandKind::Reg) return read_reg_lane(o, warp, lane);
  if (o.kind == OperandKind::Special) return read_special_u32(o.special, warp, lane);
  return 0u;
}

static bool has_flag(const std::vector<std::string>& flags, const char* name) {
  for (const auto& f : flags) {
    if (f == name) return true;
  }
  return false;
}

static std::uint32_t shfl_width_from_clamp(std::uint32_t clamp) {
  const std::uint32_t width = 32u - ((clamp >> 8) & 0x1Fu);
  if (width == 0u || width > 32u) return 32u;
  return width;
}

} // namespace

StepResult run_shfl_uop(const MicroOp& uop, WarpState& warp, ObsControl& obs) {
  StepResult r;
  if (warp.done) {
    r.warp_done = true;
    return r;
  }

  if (auto d = validate_shfl_uop(uop, warp)) {
    r.diag = *d;
    r.blocked_reason = BlockedReason::Error;
    obs.counter("uop.exec.shfl.error");
    return r;
  }

  const auto exec_mask = lane_mask_and(warp.active, uop.guard);
  const bool do_down = has_flag(uop.attrs.flags, "down");

  for (std::uint32_t lane = 0; lane < exec_mask.width && lane < 32; lane++) {
    if (!lane_mask_test(exec_mask, lane)) continue;

    auto src_self = read_operand_lane(uop.inputs[0], warp, lane);
    auto lane_param = read_operand_lane(uop.inputs[1], warp, lane);
    auto clamp_param = read_operand_lane(uop.inputs[2], warp, lane);
    auto member_param = read_operand_lane(uop.inputs[3], warp, lane);
    if (!src_self.has_value() || !lane_param.has_value() || !clamp_param.has_value() || !member_param.has_value()) {
      r.diag = Diagnostic{ "units.exec.shfl", "E_SPECIAL_UNKNOWN", "unknown special operand", std::nullopt, std::nullopt, std::nullopt };
      r.blocked_reason = BlockedReason::Error;
      obs.counter("uop.exec.shfl.error");
      return r;
    }

    const auto lane_u32 = static_cast<std::uint32_t>(lane);
    const auto lane_or_idx = static_cast<std::uint32_t>(*lane_param);
    const auto clamp = static_cast<std::uint32_t>(*clamp_param);
    const auto member_mask = static_cast<std::uint32_t>(*member_param);

    const auto width = shfl_width_from_clamp(clamp);
    const auto seg_base = lane_u32 - (lane_u32 % width);

    std::uint32_t src_lane = lane_u32;
    if (do_down) {
      const auto delta = lane_or_idx & 0x1Fu;
      const auto lane_in_seg = lane_u32 - seg_base;
      if (lane_in_seg + delta < width) {
        src_lane = lane_u32 + delta;
      }
    } else {
      src_lane = seg_base + ((lane_or_idx & 0x1Fu) % width);
    }

    std::uint64_t out_bits = *src_self;
    const bool lane_in_member = ((member_mask >> lane_u32) & 1u) != 0u;
    const bool src_in_range = src_lane < exec_mask.width && src_lane < 32u;
    const bool src_in_member = src_in_range && (((member_mask >> src_lane) & 1u) != 0u);
    if (lane_in_member && src_in_member) {
      auto src_bits = read_operand_lane(uop.inputs[0], warp, src_lane);
      if (!src_bits.has_value()) {
        r.diag = Diagnostic{ "units.exec.shfl", "E_SPECIAL_UNKNOWN", "unknown special operand", std::nullopt, std::nullopt, std::nullopt };
        r.blocked_reason = BlockedReason::Error;
        obs.counter("uop.exec.shfl.error");
        return r;
      }
      out_bits = *src_bits;
    }

    write_reg_lane(uop.outputs[0], warp, lane, out_bits);
  }

  obs.counter(do_down ? "uop.exec.shfl.down" : "uop.exec.shfl.idx");
  r.progressed = true;
  return r;
}

} // namespace gpusim::instruction_families::shfl
