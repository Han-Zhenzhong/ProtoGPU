# Post-Phase2 Instruction Family Migration Backlog

This document lists instruction families that should migrate to the Phase 2 style family-owned registry path (validator + handler + register), one by one.

Baseline status today:
- Family already migrated: SHFL
- Family modules currently present: [src/instruction/families/shfl](../../../src/instruction/families/shfl)
- Family tests currently present: [tests/unit/instruction_families](../../../tests/unit/instruction_families)

## Source-of-Truth Snapshot

Current generated asset coverage (from:
[assets/ir2uop/ir_uop_maps.generated.json](../../../assets/ir2uop/ir_uop_maps.generated.json) and
[assets/ptx2ir/ptx64_ir_maps.generated.json](../../../assets/ptx2ir/ptx64_ir_maps.generated.json)):

1. mov: desc=10, ptx=11
2. add: desc=10, ptx=10
3. ld: desc=5, ptx=5
4. setp: desc=4, ptx=4
5. shfl: desc=4, ptx=4 (already migrated)
6. st: desc=3, ptx=3
7. mul: desc=3, ptx=3
8. fma: desc=2, ptx=2
9. warp_reduce_add: desc=2, ptx=1
10. bra: desc=1, ptx=1
11. ret: desc=1, ptx=1
12. shl: desc=1, ptx=1
13. cvt: desc=1, ptx=1
14. cvta: ptx=1 (currently mapped through existing mov-style semantics)

## Recommended One-by-One Migration Order

This order prioritizes low coupling first, then higher-risk stateful semantics.

### 1) Predicate and control family
Scope:
- setp
- bra
- ret

Why first:
- Relatively small form count.
- Clear diagnostics and control-flow behavior boundaries.

Target module path:
- [src/instruction/families/predicate_control](../../../src/instruction/families/predicate_control)

### 2) Data movement and conversion family
Scope:
- mov
- cvt
- cvta mapping behavior

Why second:
- High frequency but mostly straightforward semantics.
- Good payoff: many onboarding edits stop touching global switches.

Target module path:
- [src/instruction/families/move_convert](../../../src/instruction/families/move_convert)

### 3) Integer ALU family
Scope:
- add (integer forms)
- mul
- shl

Why third:
- Shared integer data-path logic and operand checks.
- Moderate form count, good candidate for family-local validator tables.

Target module path:
- [src/instruction/families/int_alu](../../../src/instruction/families/int_alu)

### 4) Floating arithmetic family
Scope:
- fma
- add (f32 forms)

Why fourth:
- Keeps float-specific precision/bitcast behavior localized.
- Easier differential checks against existing behavior.

Target module path:
- [src/instruction/families/float_alu](../../../src/instruction/families/float_alu)

### 5) Memory access family
Scope:
- ld
- st

Why fifth:
- Highest interaction with address-space and memory model behavior.
- Better to migrate after the registry family pattern is fully stable.

Target module path:
- [src/instruction/families/memory](../../../src/instruction/families/memory)

### 6) Collective/special family
Scope:
- warp_reduce_add

Why sixth:
- Smaller footprint but specialized semantics.
- Can be finalized after core families establish stable patterns.

Target module path:
- [src/instruction/families/collective](../../../src/instruction/families/collective)

## Per-Family Migration Checklist (Template)

For each family above, follow the same pattern used by SHFL:

1. Create module skeleton:
- `<family>_validator.h/.cpp`
- `<family>_handler.h/.cpp`
- `<family>_register.h/.cpp`

2. Register family handlers in runtime bring-up:
- [src/simt/simt.cpp](../../../src/simt/simt.cpp)

3. Keep switch fallback intact while migrating:
- [src/units/exec_core.cpp](../../../src/units/exec_core.cpp)
- [src/units/mem_unit.cpp](../../../src/units/mem_unit.cpp)
- [src/units/control_unit.cpp](../../../src/units/control_unit.cpp)

4. Add family-focused tests:
- [tests/unit/instruction_families](../../../tests/unit/instruction_families)

5. Wire new test targets and wrapper allowlist:
- [CMakeLists.txt](../../../CMakeLists.txt)
- [scripts/run_unit_tests.sh](../../../scripts/run_unit_tests.sh)

6. Run phase gate verification:
- [scripts/run_unit_tests.sh](../../../scripts/run_unit_tests.sh)
- [scripts/run_integration_tests.sh](../../../scripts/run_integration_tests.sh)
- [scripts/compare_dispatch_modes.sh](../../../scripts/compare_dispatch_modes.sh)

## Definition Of Done For Each Family

1. No new global-switch edits are required for adding variants in that family.
2. Family-specific validator/handler tests pass.
3. Dispatch mode A/B equivalence remains green.
4. Wrapper and integration gates stay green.
