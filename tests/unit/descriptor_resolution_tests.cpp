#include "gpusim/instruction_desc.h"
#include "gpusim/uop_registry.h"

#include <functional>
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

std::string must_throw_message(const std::function<void()>& f) {
  try {
    f();
  } catch (const std::exception& e) {
    return e.what();
  }
  fail("expected exception, but none was thrown", __FILE__, __LINE__);
  return "";
}

void test_resolve_known_op_has_stable_id_and_enum() {
  using namespace gpusim;

  const OpId id1 = resolve_uop_id(MicroOpKind::Exec, "add");
  const OpId id2 = resolve_uop_id(MicroOpKind::Exec, "ADD");
  EXPECT_TRUE(id1 != 0u);
  EXPECT_EQ(id1, id2);

  const auto op = micro_op_name_to_enum("ADD");
  EXPECT_TRUE(op.has_value());
  if (op) EXPECT_TRUE(*op == MicroOpOp::Add);
}

void test_non_strict_accepts_unresolved_uop() {
  using namespace gpusim;

  const std::string json = R"JSON(
  {
    "insts": [
      {
        "opcode": "xop",
        "type_mod": "u32",
        "operand_kinds": ["reg", "imm"],
        "uops": [
          { "kind": "EXEC", "op": "XOP_CUSTOM", "in": [1], "out": [0] }
        ]
      }
    ]
  }
  )JSON";

  DescriptorRegistry reg;
  reg.load_json_text(json);

  InstRecord inst;
  inst.opcode = "xop";
  inst.mods.type_mod = "u32";

  Operand dst;
  dst.kind = OperandKind::Reg;
  dst.type = ValueType::U32;
  dst.reg_id = 0;

  Operand src;
  src.kind = OperandKind::Imm;
  src.type = ValueType::U32;
  src.imm_i64 = 1;

  inst.operands = {dst, src};

  const auto d = reg.lookup(inst);
  EXPECT_TRUE(d.has_value());
  if (d) {
    EXPECT_TRUE(!d->uops.empty());
    EXPECT_TRUE(d->uops[0].op == MicroOpOp::Unknown);
    EXPECT_TRUE(d->uops[0].op_id != 0u);
    EXPECT_TRUE(d->uops[0].op_name == std::string("XOP_CUSTOM"));
  }
}

void test_strict_resolution_rejects_unresolved_uop() {
  using namespace gpusim;

  const std::string json = R"JSON(
  {
    "insts": [
      {
        "opcode": "xop",
        "type_mod": "u32",
        "operand_kinds": ["reg", "imm"],
        "uops": [
          { "kind": "EXEC", "op": "XOP_CUSTOM", "in": [1], "out": [0] }
        ]
      }
    ]
  }
  )JSON";

  DescriptorRegistryLoadOptions opt;
  opt.strict_op_resolution = true;

  DescriptorRegistry reg;
  const auto msg = must_throw_message([&]() { reg.load_json_text(json, opt); });
  EXPECT_TRUE(msg.find("unknown uop op") != std::string::npos);
}

} // namespace

int main() {
  test_resolve_known_op_has_stable_id_and_enum();
  test_non_strict_accepts_unresolved_uop();
  test_strict_resolution_rejects_unresolved_uop();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
