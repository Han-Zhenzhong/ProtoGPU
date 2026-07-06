#include "gpusim/instruction_families/shfl/shfl_handler.h"

#include <iostream>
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

#define EXPECT_EQ(a, b) \
  do { \
    const auto& _a = (a); \
    const auto& _b = (b); \
    if (!(_a == _b)) fail(std::string("EXPECT_EQ failed: ") + #a + " != " + #b, __FILE__, __LINE__); \
  } while (0)

static std::size_t idx(std::size_t reg, std::uint32_t lane, std::uint32_t warp_size) {
  return reg * static_cast<std::size_t>(warp_size) + static_cast<std::size_t>(lane);
}

static gpusim::WarpState make_warp(std::uint32_t warp_size = 4) {
  gpusim::WarpState w;
  w.launch.warp_size = warp_size;
  w.active.width = warp_size;
  w.active.bits_lo = (warp_size == 0) ? 0u : ((warp_size >= 32) ? 0xFFFF'FFFFu : ((1u << warp_size) - 1u));
  w.r_u32.resize(16 * warp_size, 0);
  w.r_u64.resize(16 * warp_size, 0);
  w.p.resize(8 * warp_size, 1);

  w.r_u32[idx(1, 0, warp_size)] = 10;
  w.r_u32[idx(1, 1, warp_size)] = 20;
  w.r_u32[idx(1, 2, warp_size)] = 30;
  w.r_u32[idx(1, 3, warp_size)] = 40;
  return w;
}

static gpusim::MicroOp make_shfl_uop(const std::string& mode) {
  gpusim::MicroOp u;
  u.kind = gpusim::MicroOpKind::Exec;
  u.op = gpusim::MicroOpOp::Shfl;
  u.op_name = "SHFL";
  u.guard = gpusim::lane_mask_all(4);
  u.attrs.flags = {mode};

  gpusim::Operand dst;
  dst.kind = gpusim::OperandKind::Reg;
  dst.type = gpusim::ValueType::U32;
  dst.reg_id = 0;
  u.outputs = {dst};

  gpusim::Operand src;
  src.kind = gpusim::OperandKind::Reg;
  src.type = gpusim::ValueType::U32;
  src.reg_id = 1;

  gpusim::Operand lane;
  lane.kind = gpusim::OperandKind::Imm;
  lane.imm_i64 = (mode == "idx") ? 2 : 1;

  gpusim::Operand clamp;
  clamp.kind = gpusim::OperandKind::Imm;
  clamp.imm_i64 = ((32 - 4) << 8) | 31;

  gpusim::Operand member;
  member.kind = gpusim::OperandKind::Imm;
  member.imm_i64 = 0xF;

  u.inputs = {src, lane, clamp, member};
  return u;
}

void test_down_mode_behavior() {
  gpusim::ObsControl obs(gpusim::ObsConfig{true, 64});
  auto w = make_warp();
  auto u = make_shfl_uop("down");

  auto r = gpusim::instruction_families::shfl::run_shfl_uop(u, w, obs);
  EXPECT_TRUE(r.progressed);
  EXPECT_TRUE(!r.diag.has_value());

  EXPECT_EQ(w.r_u32[idx(0, 0, 4)], static_cast<std::uint32_t>(20));
  EXPECT_EQ(w.r_u32[idx(0, 1, 4)], static_cast<std::uint32_t>(30));
  EXPECT_EQ(w.r_u32[idx(0, 2, 4)], static_cast<std::uint32_t>(40));
  EXPECT_EQ(w.r_u32[idx(0, 3, 4)], static_cast<std::uint32_t>(40));
}

void test_idx_mode_behavior() {
  gpusim::ObsControl obs(gpusim::ObsConfig{true, 64});
  auto w = make_warp();
  auto u = make_shfl_uop("idx");

  auto r = gpusim::instruction_families::shfl::run_shfl_uop(u, w, obs);
  EXPECT_TRUE(r.progressed);
  EXPECT_TRUE(!r.diag.has_value());

  EXPECT_EQ(w.r_u32[idx(0, 0, 4)], static_cast<std::uint32_t>(30));
  EXPECT_EQ(w.r_u32[idx(0, 1, 4)], static_cast<std::uint32_t>(30));
  EXPECT_EQ(w.r_u32[idx(0, 2, 4)], static_cast<std::uint32_t>(30));
  EXPECT_EQ(w.r_u32[idx(0, 3, 4)], static_cast<std::uint32_t>(30));
}

void test_invalid_mode_rejected() {
  gpusim::ObsControl obs(gpusim::ObsConfig{true, 64});
  auto w = make_warp();
  auto u = make_shfl_uop("down");
  u.attrs.flags = {"down", "idx"};

  auto r = gpusim::instruction_families::shfl::run_shfl_uop(u, w, obs);
  EXPECT_TRUE(!r.progressed);
  EXPECT_TRUE(r.diag.has_value());
  if (r.diag) EXPECT_TRUE(r.diag->code == std::string("E_SHFL_MODE"));
}

} // namespace

int main() {
  test_down_mode_behavior();
  test_idx_mode_behavior();
  test_invalid_mode_rejected();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
