# Predicate And Control Family Design: Registry-Owned Migration

## 1. Objective

Migrate the predicate/control instruction family to a dedicated, registry-owned module path so onboarding and variant extension no longer require new central switch edits.

Target family scope in this design:
- SETP
- BRA
- RET

Companion references:
- [phase2_pilot_family.md](phase2_pilot_family.md)
- [phase2_development.md](phase2_development.md)
- [phase3_de_enum_and_resolution.md](phase3_de_enum_and_resolution.md)
- [family_migration_backlog.md](family_migration_backlog.md)

## 2. Why This Family Next

This family is a good first post-SHFL migration because:
1. Small form count and clear boundaries.
2. Control-flow semantics are centralized and testable.
3. It exercises both EXEC and CTRL dispatch paths in the new registry way.
4. Success creates a reusable template for remaining families.

## 3. Scope

### In Scope
- Introduce a dedicated predicate/control family module.
- Move SETP validation and execution logic into family-owned validator/handler.
- Move BRA and RET validation and execution logic into family-owned validator/handler.
- Register family handlers through the uop handler registry at runtime bring-up.
- Add focused family tests and differential checks.

### Out Of Scope
- Bulk migration of MOV/ADD/LD/ST in this document.
- Runtime ABI changes.
- Removal of compatibility fallback in one step.

## 4. Module Structure

Proposed layout:
- [src/instruction/families/predicate_control](../../../src/instruction/families/predicate_control)
  - predicate_control_validator.h
  - predicate_control_validator.cpp
  - predicate_control_handler.h
  - predicate_control_handler.cpp
  - predicate_control_register.h
  - predicate_control_register.cpp

Proposed tests:
- [tests/unit/instruction_families](../../../tests/unit/instruction_families)
  - predicate_control_validator_tests.cpp
  - predicate_control_handler_tests.cpp
  - predicate_control_differential_tests.cpp

Responsibilities:
1. validator
- operand arity checks
- operand kind/type constraints
- form-specific preconditions

2. handler
- semantic execution only
- deterministic step result behavior
- family-scoped counters and diagnostics

3. register
- bind canonical keys into registry
- attach display name and metadata

## 5. Registry Contract

Canonical keys to register:
1. EXEC:SETP
2. CTRL:BRA
3. CTRL:RET

Registration flow:
1. Simt bring-up creates registry.
2. predicate_control_register adds all three handlers.
3. Registry freezes before execution starts.

Integration point:
- [src/simt/simt.cpp](../../../src/simt/simt.cpp)

## 6. Data And Resolution Contract

This migration follows Phase 3 canonical resolution rules:
1. Descriptor op strings resolve through canonical names.
2. Canonical names for this family are SETP, BRA, RET.
3. Unknown op names remain fail-fast during descriptor load.

Assets remain data-driven:
- [assets/ptx2ir/fragments](../../../assets/ptx2ir/fragments)
- [assets/ir2uop/fragments](../../../assets/ir2uop/fragments)

## 7. Execution Semantics Ownership

### 7.1 SETP (EXEC)

Family module owns:
1. Predicate comparison form checks.
2. Comparison result computation.
3. Destination predicate write semantics.

### 7.2 BRA (CTRL)

Family module owns:
1. Branch-target operand checks.
2. Branch decision behavior and PC update contract.
3. Deterministic diagnostics for invalid target forms.

### 7.3 RET (CTRL)

Family module owns:
1. Zero-operand form contract.
2. Return/termination control effect.
3. Deterministic completion behavior.

## 8. Diagnostics And Observability Contract

Family-scoped diagnostic prefix:
- units.predicate_control

Suggested diagnostic codes:
1. E_PCTRL_ARITY
2. E_PCTRL_TYPE
3. E_PCTRL_TARGET
4. E_PCTRL_STATE

Minimum counters:
1. uop.exec.pctrl.setp
2. uop.ctrl.pctrl.bra
3. uop.ctrl.pctrl.ret
4. uop.pctrl.error

Trace/display naming:
- Registry metadata display name is authoritative.

## 9. Fallback And Rollout Safety

Migration policy mirrors prior phases:
1. Keep switch fallback path available during rollout.
2. For migrated family onboarding, avoid introducing new global switch edits.
3. Differential tests gate semantic parity before promoting module-owned path.

Relevant fallback paths:
- [src/units/exec_core.cpp](../../../src/units/exec_core.cpp)
- [src/units/control_unit.cpp](../../../src/units/control_unit.cpp)
- [src/units/mem_unit.cpp](../../../src/units/mem_unit.cpp)

## 10. Test Strategy

### 10.1 Validator Unit Tests

1. Valid SETP forms pass.
2. Valid BRA and RET forms pass.
3. Invalid arity/type/target forms fail with deterministic codes.

### 10.2 Handler Unit Tests

1. SETP updates predicate destination correctly.
2. BRA applies expected control-flow action.
3. RET applies expected return/termination action.

### 10.3 Differential Tests

1. Compare legacy behavior vs family-module behavior on golden vectors.
2. Require parity for outcomes, diagnostics, and key counters.

### 10.4 Phase Gate Verification

1. [scripts/run_unit_tests.sh](../../../scripts/run_unit_tests.sh)
2. [scripts/run_integration_tests.sh](../../../scripts/run_integration_tests.sh)
3. [scripts/compare_dispatch_modes.sh](../../../scripts/compare_dispatch_modes.sh)

## 11. Risks And Mitigations

Risk 1: Control-flow semantic drift (BRA/RET).
- Mitigation: focused differential vectors around branch and return edges.

Risk 2: Incomplete descriptor/form coverage.
- Mitigation: coverage checks against generated asset entries for SETP/BRA/RET forms.

Risk 3: Mixed-path confusion during transition.
- Mitigation: keep ownership clear in module docs and enforce family-scoped tests as merge gate.

## 12. Deliverables

1. Predicate/control family module (validator/handler/register).
2. Family-scoped diagnostics and counters.
3. Unit + differential test targets and wrapper wiring.
4. Migration notes in docs and backlog status update.

## 13. Exit Criteria

This family migration is complete when:
1. SETP/BRA/RET variants are onboarded via family module + assets only.
2. No new central switch edits are needed for this family.
3. Differential and wrapper/integration gates are green.
4. Dispatch mode A/B equivalence remains green on smoke workload checks.
