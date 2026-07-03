#include "gpusim/observability.h"
#include "gpusim/uop_registry.h"
#include "gpusim/units.h"

#include <cstdint>
#include <iostream>
#include <optional>
#include <string>

namespace {

int g_failures = 0;

void fail(const std::string& msg, const char* file, int line) {
  g_failures++;
  std::cerr << file << ":" << line << ": " << msg << "\n";
}

#define EXPECT_TRUE(cond) \
  do { \
    if (!(cond)) fail(std::string("EXPECT_TRUE failed: ") + #cond, __FILE__, __LINE__); \
  } while (0)

std::optional<std::uint64_t> find_counter(const gpusim::ObsControl& obs, const std::string& key) {
  for (const auto& kv : obs.counters_snapshot()) {
    if (kv.first == key) return kv.second;
  }
  return std::nullopt;
}

gpusim::WarpState make_warp(std::uint32_t warp_size = 1) {
  gpusim::WarpState w;
  w.launch.warp_size = warp_size;
  w.active.width = warp_size;
  w.active.bits_lo = (warp_size >= 32) ? 0xFFFF'FFFFu : ((warp_size == 0) ? 0u : ((1u << warp_size) - 1u));
  w.r_u32.resize(8 * warp_size, 0);
  w.r_u64.resize(8 * warp_size, 0);
  w.p.resize(8 * warp_size, 1);
  return w;
}

void test_registry_hit_exec_path() {
  using namespace gpusim;

  ObsControl obs(ObsConfig{true, 128});
  UopHandlerRegistry reg;
  reg.register_handler(
      UopKey{MicroOpKind::Exec, "CUSTOM"},
      [](const MicroOp&, WarpState&, ObsControl& o) {
        o.counter("uop.dispatch.bridge.hit");
        StepResult r;
        r.progressed = true;
        return r;
      },
      UopHandlerMetadata{"CUSTOM", "exec", ""});
  reg.freeze();

  ExecCore exec(&reg, UopDispatchMode::RegistryFirst);
  auto warp = make_warp(1);

  MicroOp u;
  u.kind = MicroOpKind::Exec;
  u.op = MicroOpOp::Mov;
  u.op_name = "CUSTOM";
  u.guard = gpusim::lane_mask_all(1);

  auto r = exec.step(u, warp, obs);
  EXPECT_TRUE(r.progressed);
  EXPECT_TRUE(find_counter(obs, "uop.dispatch.bridge.hit").value_or(0) == 1);
}

void test_registry_miss_falls_back_to_switch() {
  using namespace gpusim;

  ObsControl obs(ObsConfig{true, 128});
  UopHandlerRegistry reg;
  reg.freeze();

  ExecCore exec(&reg, UopDispatchMode::RegistryFirst);
  auto warp = make_warp(1);

  MicroOp u;
  u.kind = MicroOpKind::Exec;
  u.op = MicroOpOp::Mov;
  u.op_name = "MOV";
  u.guard = gpusim::lane_mask_all(1);

  Operand out;
  out.kind = OperandKind::Reg;
  out.type = ValueType::U32;
  out.reg_id = 0;

  Operand in;
  in.kind = OperandKind::Imm;
  in.imm_i64 = 7;

  u.outputs = {out};
  u.inputs = {in};

  auto r = exec.step(u, warp, obs);
  EXPECT_TRUE(r.progressed);
  EXPECT_TRUE(find_counter(obs, "uop.dispatch.registry_miss.exec").value_or(0) == 1);
}

} // namespace

int main() {
  test_registry_hit_exec_path();
  test_registry_miss_falls_back_to_switch();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
