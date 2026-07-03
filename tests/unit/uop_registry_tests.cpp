#include "gpusim/uop_registry.h"
#include "gpusim/observability.h"
#include "gpusim/units.h"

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

void test_register_lookup_and_canonicalization() {
  using namespace gpusim;

  UopHandlerRegistry reg;
  const bool ok = reg.register_handler(
      UopKey{MicroOpKind::Exec, " mov "},
      [](const MicroOp&, WarpState&, ObsControl&) {
        StepResult r;
        r.progressed = true;
        return r;
      },
      UopHandlerMetadata{"MOV", "exec", ""});
  EXPECT_TRUE(ok);

  const auto* fn = reg.lookup(UopKey{MicroOpKind::Exec, "MOV"});
  EXPECT_TRUE(fn != nullptr);
}

void test_duplicate_registration_rejected() {
  using namespace gpusim;

  UopHandlerRegistry reg;
  const bool first = reg.register_handler(
      UopKey{MicroOpKind::Exec, "ADD"},
      [](const MicroOp&, WarpState&, ObsControl&) {
        StepResult r;
        r.progressed = true;
        return r;
      },
      UopHandlerMetadata{"ADD", "exec", ""});
  const bool second = reg.register_handler(
      UopKey{MicroOpKind::Exec, "ADD"},
      [](const MicroOp&, WarpState&, ObsControl&) {
        StepResult r;
        r.progressed = true;
        return r;
      },
      UopHandlerMetadata{"ADD", "exec", ""});

  EXPECT_TRUE(first);
  EXPECT_TRUE(!second);
}

void test_freeze_blocks_registration() {
  using namespace gpusim;

  UopHandlerRegistry reg;
  EXPECT_TRUE(reg.freeze());
  EXPECT_TRUE(reg.frozen());

  const bool ok = reg.register_handler(
      UopKey{MicroOpKind::Exec, "MUL"},
      [](const MicroOp&, WarpState&, ObsControl&) {
        StepResult r;
        r.progressed = true;
        return r;
      },
      UopHandlerMetadata{"MUL", "exec", ""});

  EXPECT_TRUE(!ok);
}

void test_lookup_miss_returns_null() {
  using namespace gpusim;

  UopHandlerRegistry reg;
  const auto* fn = reg.lookup(UopKey{MicroOpKind::Mem, "LD"});
  EXPECT_TRUE(fn == nullptr);
}

} // namespace

int main() {
  test_register_lookup_and_canonicalization();
  test_duplicate_registration_rejected();
  test_freeze_blocks_registration();
  test_lookup_miss_returns_null();

  if (g_failures) {
    std::cerr << "FAILURES: " << g_failures << "\n";
    return 1;
  }
  std::cout << "OK\n";
  return 0;
}
