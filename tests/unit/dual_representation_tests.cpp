#include "gpusim/instruction_desc.h"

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

void test_known_op_has_enum_and_op_id() {
  using namespace gpusim;

  const std::string json = R"JSON(
  {
    "insts": [
      {
        "opcode": "mov",
        "type_mod": "u32",
        "operand_kinds": ["reg", "imm"],
        "uops": [
          { "kind": "EXEC", "op": "MOV", "in": [1], "out": [0] }
        ]
      }
    ]
  }
  )JSON";

  DescriptorRegistry reg;
  reg.load_json_text(json);

  InstRecord inst;
  inst.opcode = "mov";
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
  if (!d) return;

  Expander ex;
  const auto uops = ex.expand(inst, *d, 4);
  EXPECT_TRUE(uops.size() == 1);
  EXPECT_TRUE(uops[0].op == MicroOpOp::Mov);
  EXPECT_TRUE(uops[0].op_id != 0u);
  EXPECT_TRUE(uops[0].op_name == std::string("MOV"));
}

void test_unresolved_op_has_unknown_enum_and_op_id() {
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
  if (!d) return;

  Expander ex;
  const auto uops = ex.expand(inst, *d, 4);
  EXPECT_TRUE(uops.size() == 1);
  EXPECT_TRUE(uops[0].op == MicroOpOp::Unknown);
  EXPECT_TRUE(uops[0].op_id != 0u);
  EXPECT_TRUE(uops[0].op_name == std::string("XOP_CUSTOM"));
}

} // namespace

int main() {
  test_known_op_has_enum_and_op_id();
  test_unresolved_op_has_unknown_enum_and_op_id();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
