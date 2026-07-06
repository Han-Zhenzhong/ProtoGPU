# Predicate/Control Family Development Guide: Registry-Owned Migration

## 1. Purpose

This document is the implementation playbook for migrating the predicate/control family (`SETP`, `BRA`, `RET`) to the new registry-owned path.

Design intent is documented in:
- docs/doc_design/instruction_extensibility/predicate_control_family_design.md

This guide adds:
1. Dependency-ordered implementation plan
2. Concrete file-by-file integration points
3. PR slicing for low-risk rollout
4. Verification gates, rollback controls, and acceptance criteria

## 2. Goal

Move predicate/control semantics ownership from central unit switches to a dedicated family module registered through `UopHandlerRegistry`, while keeping fallback safety during migration.

Target family scope:
1. `SETP` (EXEC)
2. `BRA` (CTRL)
3. `RET` (CTRL)

## 3. Success Criteria

This migration is successful when all items below are true.

1. `SETP`/`BRA`/`RET` logic is module-owned (validator + handler + register).
2. Runtime registration of these ops is family-owned from Simt bring-up.
3. Adding new variants for this family does not require new central switch edits.
4. Differential checks against baseline behavior pass.
5. Unit/integration wrappers and dispatch mode A/B comparison remain green.

## 4. Constraints and Non-Goals

1. Do not remove switch fallback for non-migrated families.
2. Do not redesign schemas in this migration.
3. Do not batch-migrate unrelated families in this PR set.
4. Keep rollout additive and reversible.

## 5. Codebase Integration Points

## 5.1 New Files to Add

Family module:
- src/instruction/families/predicate_control/predicate_control_validator.h
- src/instruction/families/predicate_control/predicate_control_validator.cpp
- src/instruction/families/predicate_control/predicate_control_handler.h
- src/instruction/families/predicate_control/predicate_control_handler.cpp
- src/instruction/families/predicate_control/predicate_control_register.h
- src/instruction/families/predicate_control/predicate_control_register.cpp

Family tests:
- tests/unit/instruction_families/predicate_control_validator_tests.cpp
- tests/unit/instruction_families/predicate_control_handler_tests.cpp
- tests/unit/instruction_families/predicate_control_differential_tests.cpp

## 5.2 Existing Files to Modify

Runtime registration/wiring:
- src/simt/simt.cpp

Build/test wiring:
- CMakeLists.txt
- scripts/run_unit_tests.sh

Fallback and compatibility touch points (read/verify behavior, avoid broad edits):
- src/units/exec_core.cpp
- src/units/control_unit.cpp
- src/units/mem_unit.cpp

Optional fixture/workload coverage updates:
- tests/fixtures/ptx/
- assets/ptx2ir/fragments/
- assets/ir2uop/fragments/

## 6. Module Architecture

## 6.1 Responsibilities

1. `predicate_control_validator`
- Validate operand arity and type contracts for `SETP`/`BRA`/`RET`
- Validate control-target preconditions for `BRA`
- Return deterministic, family-scoped diagnostics

2. `predicate_control_handler`
- Execute family semantics only
- Invoke validator before semantic execution
- Emit family-scoped counters

3. `predicate_control_register`
- Register canonical keys into `UopHandlerRegistry`
- Provide display metadata for observability

## 6.2 Canonical Registry Keys

1. `EXEC:SETP`
2. `CTRL:BRA`
3. `CTRL:RET`

## 6.3 Diagnostics Contract

Use module prefix `units.predicate_control` with codes:
1. `E_PCTRL_ARITY`
2. `E_PCTRL_TYPE`
3. `E_PCTRL_TARGET`
4. `E_PCTRL_STATE`

## 6.4 Observability Contract

Minimum counters:
1. `uop.exec.pctrl.setp`
2. `uop.ctrl.pctrl.bra`
3. `uop.ctrl.pctrl.ret`
4. `uop.pctrl.error`

Trace display names should be registry metadata authoritative.

## 7. Dependency-Ordered Work Packages

## 7.1 WP0: Baseline Capture

1. Capture baseline with current code path:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json

2. Record:
- pass/fail status
- selected `SETP`/`BRA`/`RET` diagnostics/counters

## 7.2 WP1: Family Skeleton (No Behavior Change)

1. Add `predicate_control` module files with stubs.
2. Add build wiring only.
3. Keep runtime behavior unchanged.

Expected result:
- full build and existing tests remain green.

## 7.3 WP2: Extract Validation Rules

1. Move `SETP`/`BRA`/`RET`-specific validation into family validator.
2. Preserve current behavior and diagnostic meaning.
3. Add validator unit tests.

Expected result:
- validator tests green
- no runtime behavior drift

## 7.4 WP3: Implement Family Handler

1. Move family semantics into handler implementation.
2. Preserve deterministic behavior and side effects.
3. Add handler tests for core and edge cases.

Expected result:
- handler tests green
- compatibility behavior preserved

## 7.5 WP4: Family Registration and Runtime Wiring

1. Register `EXEC:SETP`, `CTRL:BRA`, `CTRL:RET` in `predicate_control_register`.
2. Wire registration call into SimtExecutor bring-up.
3. Keep fallback path available for migration safety.

Expected result:
- migrated family is registry-owned at runtime registration level.

## 7.6 WP5: Differential and Equivalence Gates

1. Add differential tests comparing baseline vs family module behavior.
2. Cover valid and invalid forms for all three ops.
3. Verify dispatch mode A/B parity remains green.

Expected result:
- no semantic drift unless explicitly documented and approved.

## 7.7 WP6: Wrapper/CI Alignment and Finalization

1. Add new test targets to `CMakeLists.txt`.
2. Update allowlist in `scripts/run_unit_tests.sh`.
3. Run phase gate suites and archive key outputs for signoff.

Expected result:
- wrappers and CI pass with migrated family.

## 8. PR Slicing Plan

PR-1:
- family skeleton files + build wiring

PR-2:
- validator extraction + validator tests

PR-3:
- handler extraction + handler tests

PR-4:
- register module + simt integration

PR-5:
- differential tests + wrapper allowlist updates

PR-6:
- doc hardening + diagnostics/counter catalog update

Each PR should stay bisectable and keep behavior changes paired with dedicated tests.

## 9. Verification Matrix

## 9.1 Core Regression Tests

Run after major milestones:
- gpu-sim-inst-desc-tests
- gpu-sim-simt-tests
- gpu-sim-memory-tests
- gpu-sim-observability-contract-tests
- gpu-sim-public-api-tests
- gpu-sim-tiny-gpt2-mincov-tests

## 9.2 New Family Tests

Run after WP2 onward:
- gpu-sim-predicate-control-validator-tests
- gpu-sim-predicate-control-handler-tests
- gpu-sim-predicate-control-differential-tests

## 9.3 Wrapper and Integration Gates

Phase gate runs:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json

## 9.4 Pass Conditions

1. Differential tests show baseline-equivalent behavior.
2. No unexpected new diagnostics in covered workloads.
3. Wrapper and integration suites remain green.
4. Dispatch mode A/B equivalence remains green.

## 10. Rollback Strategy

Immediate rollback path:
1. Disable family register call in Simt bring-up.
2. Keep switch fallback path active.
3. Force `switch_only` via config when needed.

Rollback must not require schema rollback or unrelated family changes.

## 11. Acceptance Checklist

1. `SETP`/`BRA`/`RET` registration and execution ownership is in `predicate_control` module.
2. No new central switch edits are needed for family variant onboarding.
3. Validator, handler, and differential family tests pass.
4. Unit/integration wrappers pass.
5. Dispatch mode A/B equivalence gate passes.

## 12. Handoff Notes

After signoff, capture a reusable family-migration template from this implementation:
1. folder and file skeleton
2. validator contract pattern
3. register integration pattern
4. differential test pattern

This template should be reused for the next family in the backlog.
