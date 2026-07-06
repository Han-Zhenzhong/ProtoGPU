#include "gpusim/instruction_families/shfl/shfl_validator.h"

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

static gpusim::WarpState make_warp(std::uint32_t warp_size = 4) {
  gpusim::WarpState w;
  w.launch.warp_size = warp_size;
  w.active.width = warp_size;
  w.active.bits_lo = (warp_size == 0) ? 0u : ((warp_size >= 32) ? 0xFFFF'FFFFu : ((1u << warp_size) - 1u));
  w.r_u32.resize(16 * warp_size, 0);
  w.r_u64.resize(16 * warp_size, 0);
  w.p.resize(8 * warp_size, 1);
  return w;
}

static gpusim::MicroOp make_shfl_uop() {
  gpusim::MicroOp u;
  u.kind = gpusim::MicroOpKind::Exec;
  u.op = gpusim::MicroOpOp::Shfl;
  u.op_name = "SHFL";
  u.guard = gpusim::lane_mask_all(4);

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
  lane.imm_i64 = 1;

  gpusim::Operand clamp;
  clamp.kind = gpusim::OperandKind::Imm;
  clamp.imm_i64 = ((32 - 4) << 8) | 31;

  gpusim::Operand member;
  member.kind = gpusim::OperandKind::Imm;
  member.imm_i64 = 0xF;

  u.inputs = {src, lane, clamp, member};
  return u;
}

void test_validator_accepts_down_mode() {
  auto w = make_warp();
  auto u = make_shfl_uop();
  u.attrs.flags = {"down"};
  const auto d = gpusim::instruction_families::shfl::validate_shfl_uop(u, w);
  EXPECT_TRUE(!d.has_value());
}

void test_validator_rejects_bad_arity() {
  auto w = make_warp();
  auto u = make_shfl_uop();
  u.attrs.flags = {"down"};
  u.inputs.pop_back();
  const auto d = gpusim::instruction_families::shfl::validate_shfl_uop(u, w);
  EXPECT_TRUE(d.has_value());
  if (d) EXPECT_TRUE(d->code == std::string("E_SHFL_ARITY"));
}

void test_validator_rejects_mode_conflict() {
  auto w = make_warp();
  auto u = make_shfl_uop();
  u.attrs.flags = {"down", "idx"};
  const auto d = gpusim::instruction_families::shfl::validate_shfl_uop(u, w);
  EXPECT_TRUE(d.has_value());
  if (d) EXPECT_TRUE(d->code == std::string("E_SHFL_MODE"));
}

void test_validator_rejects_non_reg_output() {
  auto w = make_warp();
  auto u = make_shfl_uop();
  u.attrs.flags = {"idx"};
  u.outputs[0].kind = gpusim::OperandKind::Imm;
  const auto d = gpusim::instruction_families::shfl::validate_shfl_uop(u, w);
  EXPECT_TRUE(d.has_value());
  if (d) EXPECT_TRUE(d->code == std::string("E_SHFL_TYPE"));
}

} // namespace

int main() {
  test_validator_accepts_down_mode();
  test_validator_rejects_bad_arity();
  test_validator_rejects_mode_conflict();
  test_validator_rejects_non_reg_output();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
