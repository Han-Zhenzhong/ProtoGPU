# Phase 1 Development Guide: Registry-First Uop Dispatch With Safe Fallback

## 1. Purpose

This document is the implementation playbook for Phase 1.

Design intent is documented in:
- docs/doc_design/instruction_extensibility/phase1_registry_parallel.md

This guide adds:
1. File-level change plan
2. API definitions and code skeletons
3. Incremental PR sequencing
4. Verification gates and rollback strategy

## 2. Success Criteria

Phase 1 implementation is successful when all criteria below are true.

1. Runtime supports dispatch modes:
- switch_only
- registry_first

2. In registry_first mode:
- handler lookup hit executes via registry
- handler lookup miss falls back to existing switch path
- miss count is observable in counters

3. Existing behavior is unchanged for current instruction set.

4. Existing test wrappers and CI pass without requiring workload JSON/schema migration.

## 3. Constraints and Non-Goals

1. Do not remove MicroOpOp enum in this phase.
2. Do not break existing descriptor JSON schemas.
3. Do not re-implement all instruction semantics in one PR.
4. Prefer additive and reversible changes.

## 4. Codebase Integration Points

## 4.1 Primary Files to Touch

Core contracts and config:
- include/gpusim/contracts.h
- include/gpusim/simt.h
- src/runtime/runtime.cpp
- tests/unit/config_parse_tests.cpp

Registry implementation:
- include/gpusim/uop_registry.h (new)
- src/instruction/uop_registry.cpp (new)

Instruction loading and expansion:
- src/instruction/descriptor_registry.cpp
- src/instruction/expander.cpp

Unit dispatch integration:
- include/gpusim/units.h
- src/units/exec_core.cpp
- src/units/mem_unit.cpp
- src/units/control_unit.cpp

SIMT observability mapping:
- src/simt/simt.cpp

Build and tests:
- CMakeLists.txt
- tests/unit/uop_registry_tests.cpp (new)
- tests/unit/uop_dispatch_bridge_tests.cpp (new)

## 4.2 Existing Functional Baselines

Before implementation, keep a baseline snapshot from:
- gpu-sim-inst-desc-tests
- gpu-sim-simt-tests
- gpu-sim-memory-tests
- gpu-sim-observability-contract-tests
- gpu-sim-config-parse-tests
- gpu-sim-tiny-gpt2-mincov-tests

Optional wrapper run:
- scripts/run_unit_tests.sh

## 5. New APIs and Data Types

## 5.1 Dispatch Mode

Add dispatch mode to simulation config.

In include/gpusim/simt.h:

```cpp
enum class UopDispatchMode : std::uint8_t {
  SwitchOnly,
  RegistryFirst,
};

struct SimConfig final {
  // existing fields...
  UopDispatchMode uop_dispatch_mode = UopDispatchMode::RegistryFirst;
};
```

In src/runtime/runtime.cpp, parse config field:
- sim.uop_dispatch_mode = "switch_only" | "registry_first"

Compatibility:
- missing field defaults to registry_first.
- unknown value falls back to registry_first and emits warning-style diagnostic event if observability enabled.

## 5.2 MicroOp Additive Field

In include/gpusim/contracts.h add:

```cpp
struct MicroOp final {
  MicroOpKind kind = MicroOpKind::Exec;
  MicroOpOp op = MicroOpOp::Mov;
  std::string op_name; // canonical uppercase op string
  // existing fields...
};
```

Population rules:
1. descriptor parser sets op_name from JSON op string.
2. if empty, fallback converter maps enum to canonical string.

## 5.3 Uop Registry Contract

New public header:
- include/gpusim/uop_registry.h

Suggested API:

```cpp
namespace gpusim {

struct UopKey final {
  MicroOpKind kind = MicroOpKind::Exec;
  std::string op_name; // canonical uppercase

  bool operator==(const UopKey& rhs) const;
};

struct UopHandlerMetadata final {
  std::string display_name;
  std::string category; // exec|mem|ctrl
  std::string version_tag;
};

using UopHandlerFn = std::function<StepResult(const MicroOp&, WarpState&, ObsControl&)>;

class UopHandlerRegistry final {
public:
  bool register_handler(const UopKey& key, UopHandlerFn fn, UopHandlerMetadata meta);
  const UopHandlerFn* lookup(const UopKey& key) const;
  const UopHandlerMetadata* metadata(const UopKey& key) const;

  bool freeze();
  bool frozen() const;

private:
  // internal maps
};

std::string canonicalize_uop_name(std::string s);
std::string micro_op_enum_to_name(MicroOpOp op);

} // namespace gpusim
```

Behavior requirements:
1. Duplicate key registration returns false.
2. Register after freeze returns false.
3. Lookup is read-only and lock-free after freeze.

## 6. Implementation Milestones

## 6.1 Milestone M0: Safety Rails and Baseline

1. Add baseline test execution note in PR description template.
2. Record current observability counters for a smoke workload.
3. Ensure no semantic changes are included yet.

Output:
- baseline logs and pass/fail snapshot attached to PR.

## 6.2 Milestone M1: Add Registry Module (No Callers Yet)

1. Create include/gpusim/uop_registry.h.
2. Create src/instruction/uop_registry.cpp.
3. Add focused tests:
- tests/unit/uop_registry_tests.cpp
4. Add target to CMakeLists.txt.

Tests in this milestone:
1. register and lookup hit
2. duplicate registration failure
3. freeze blocks mutation
4. lookup miss returns null

No existing runtime path should change in M1.

## 6.3 Milestone M2: Add op_name Plumbing

1. Add op_name field in MicroOp.
2. In descriptor load path, preserve canonical op string.
3. In expander path, carry op_name to emitted MicroOp.
4. Add fallback mapping from enum if op_name is absent.

Tests to add/update:
- inst descriptor tests asserting op_name populated for known uops.

## 6.4 Milestone M3: Registry-First Bridge in Units

1. Extend ExecCore/ControlUnit/MemUnit with optional registry reference.

In include/gpusim/units.h, add constructors such as:

```cpp
class ExecCore final {
public:
  explicit ExecCore(const UopHandlerRegistry* reg = nullptr, UopDispatchMode mode = UopDispatchMode::RegistryFirst);
  StepResult step(const MicroOp& uop, WarpState& warp, ObsControl& obs);
private:
  const UopHandlerRegistry* reg_;
  UopDispatchMode mode_;
};
```

2. In each step method:
- if mode == switch_only: use existing switch
- else:
  - build key from uop.kind + uop.op_name (fallback enum name if empty)
  - lookup handler
  - if hit: execute handler
  - if miss: increment miss counter and continue switch

Miss counters:
- uop.dispatch.registry_miss.exec
- uop.dispatch.registry_miss.mem
- uop.dispatch.registry_miss.ctrl

3. Add bridge tests:
- tests/unit/uop_dispatch_bridge_tests.cpp

## 6.5 Milestone M4: Runtime Wiring and Built-in Registration

1. Build and own one registry instance in SimtExecutor.
2. Register built-in handlers at SimtExecutor construction.
3. Freeze registry after registration.
4. Pass registry pointer and dispatch mode to units.

Built-in registration strategy for Phase 1:
1. Use adapter handlers that call extracted helper functions from current switch implementations.
2. Keep switch path unchanged to preserve fallback.

Important:
- avoid duplicated business logic by extracting per-op helper functions once and reusing in both paths.

## 6.6 Milestone M5: Observability Name Source Migration

In src/simt/simt.cpp:
1. Replace hard-coded uop name switch with:
- registry metadata display_name if key is registered
- fallback enum-based name otherwise

2. Add counter:
- uop.dispatch.name_fallback

Expected result:
- same emitted uop names for existing operations.

## 6.7 Milestone M6: Validation and Hardening

1. Run full unit and integration wrappers.
2. Compare selected traces between switch_only and registry_first.
3. Add deterministic checks for same input producing same diagnostics and counters (except expected registry metrics).

## 7. Suggested PR Breakdown

PR-1:
- registry module + tests

PR-2:
- op_name plumbing + tests

PR-3:
- dispatch_mode config parse + tests

PR-4:
- unit bridge integration + bridge tests

PR-5:
- runtime registration wiring + observability name source update

PR-6:
- cleanup, metrics, docs finalization

Each PR should remain bisectable and behavior-preserving.

## 8. Verification Matrix

## 8.1 Functional Matrix

Run all rows in both modes:
- switch_only
- registry_first

Test rows:
1. gpu-sim-inst-desc-tests
2. gpu-sim-simt-tests
3. gpu-sim-memory-tests
4. gpu-sim-observability-contract-tests
5. gpu-sim-config-parse-tests
6. gpu-sim-public-api-tests
7. gpu-sim-tiny-gpt2-mincov-tests

Pass condition:
- all rows pass in both modes.

## 8.2 Behavioral Equivalence Checks

For selected workloads, compare:
1. completion status
2. diagnostics (module/code/message)
3. key counters excluding registry instrumentation counters

## 8.3 Performance Guardrail

Capture wall-clock for tiny-gpt2-mincov and one stream smoke workload.

Guardrail target for Phase 1:
- no more than 5 percent slowdown in registry_first mode.

## 9. Rollback and Kill Switch

Immediate rollback path:
1. set sim.uop_dispatch_mode to switch_only
2. keep registry module compiled but inactive

If regression appears in production-like runs:
1. switch to switch_only
2. retain logs with registry miss/hit counters
3. fix and re-enable registry_first

## 10. Development Checklist

1. Implement registry API and tests.
2. Add config enum and parser.
3. Add op_name to MicroOp and descriptor plumbing.
4. Integrate registry-first bridge in 3 units.
5. Add built-in registrations and freeze semantics.
6. Migrate uop display name to registry metadata with fallback.
7. Pass full verification matrix in both modes.
8. Update design docs and release notes.

## 11. Acceptance Handoff Template

Use this template in final Phase 1 completion PR.

1. Scope delivered:
- [ ] Registry module
- [ ] Dispatch mode config
- [ ] op_name plumbing
- [ ] Unit bridge integration
- [ ] Observability name migration

2. Evidence:
- [ ] Test matrix output attached
- [ ] Equivalence diff attached
- [ ] Perf guardrail report attached

3. Runtime defaults:
- [ ] registry_first default enabled
- [ ] switch_only verified as rollback path

4. Known gaps for Phase 2:
- [ ] pilot family selected
- [ ] module boundary template prepared
