#pragma once

#include "gpusim/contracts.h"
#include "gpusim/memory.h"
#include "gpusim/observability.h"
#include "gpusim/uop_registry.h"

#include <cstdint>
#include <optional>
#include <unordered_map>
#include <vector>

namespace gpusim {

struct SimtFrame final {
  PC pc = 0;
  LaneMask active;
  PC reconv_pc = 0;
  bool is_join = false;
};

struct WarpState final {
  // Launch / context metadata
  LaunchConfig launch;
  Dim3 ctaid;
  std::uint32_t warpid = 0;                 // warp index within CTA
  std::uint32_t lane_base_thread_linear = 0; // warpid * warp_size

  PC pc = 0;
  bool done = false;
  LaneMask active;

  LaneMask exited;
  std::vector<SimtFrame> simt_stack;

  // Lane-wise storage in reg-major layout: [reg][lane]
  std::vector<std::uint32_t> r_u32;
  std::vector<std::uint64_t> r_u64;
  std::vector<std::uint8_t> p;
};

class ExecCore final {
public:
  explicit ExecCore(const UopHandlerRegistry* reg = nullptr,
                    UopDispatchMode mode = UopDispatchMode::RegistryFirst)
      : reg_(reg), mode_(mode) {}

  StepResult step(const MicroOp& uop, WarpState& warp, ObsControl& obs);
  StepResult step_switch_only(const MicroOp& uop, WarpState& warp, ObsControl& obs);

private:
  const UopHandlerRegistry* reg_ = nullptr;
  UopDispatchMode mode_ = UopDispatchMode::RegistryFirst;
};

class ControlUnit final {
public:
  explicit ControlUnit(const UopHandlerRegistry* reg = nullptr,
                       UopDispatchMode mode = UopDispatchMode::RegistryFirst)
      : reg_(reg), mode_(mode) {}

  StepResult step(const MicroOp& uop, WarpState& warp, ObsControl& obs);
  StepResult step_switch_only(const MicroOp& uop, WarpState& warp, ObsControl& obs);

private:
  const UopHandlerRegistry* reg_ = nullptr;
  UopDispatchMode mode_ = UopDispatchMode::RegistryFirst;
};

class MemUnit final {
public:
  explicit MemUnit(IMemoryModel& mem,
                   const UopHandlerRegistry* reg = nullptr,
                   UopDispatchMode mode = UopDispatchMode::RegistryFirst)
      : mem_(mem), reg_(reg), mode_(mode) {}

  StepResult step(const MicroOp& uop, WarpState& warp, ObsControl& obs);
  StepResult step_switch_only(const MicroOp& uop, WarpState& warp, ObsControl& obs);

private:
  IMemoryModel& mem_;
  const UopHandlerRegistry* reg_ = nullptr;
  UopDispatchMode mode_ = UopDispatchMode::RegistryFirst;

  // Minimal Local memory model for bring-up: sparse byte-addressable storage.
  // Keyed by a per-thread unique address (derived from CTA + lane + local offset).
  std::unordered_map<std::uint64_t, std::uint8_t> local_;
};

} // namespace gpusim
