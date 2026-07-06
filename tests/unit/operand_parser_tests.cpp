#include "gpusim/instruction_desc.h"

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

std::string must_throw_message(const std::function<void()>& f) {
  try {
    f();
  } catch (const std::exception& e) {
    return e.what();
  }
  fail("expected exception, but none was thrown", __FILE__, __LINE__);
  return "";
}

void test_operand_aliases_are_supported() {
  using namespace gpusim;

  const std::string json = R"JSON(
  {
    "insts": [
      {
        "opcode": "mov",
        "type_mod": "u32",
        "operand_kinds": ["register", "immediate"],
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
  src.imm_i64 = 7;

  inst.operands = {dst, src};
  const auto d = reg.lookup(inst);
  EXPECT_TRUE(d.has_value());
}

void test_unknown_operand_kind_rejected() {
  using namespace gpusim;

  const std::string json = R"JSON(
  {
    "insts": [
      {
        "opcode": "mov",
        "type_mod": "u32",
        "operand_kinds": ["reg", "nonsense_kind"],
        "uops": [
          { "kind": "EXEC", "op": "MOV", "in": [1], "out": [0] }
        ]
      }
    ]
  }
  )JSON";

  DescriptorRegistry reg;
  const auto msg = must_throw_message([&]() { reg.load_json_text(json); });
  EXPECT_TRUE(msg.find("unknown operand kind") != std::string::npos);
}

} // namespace

int main() {
  test_operand_aliases_are_supported();
  test_unknown_operand_kind_rejected();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
