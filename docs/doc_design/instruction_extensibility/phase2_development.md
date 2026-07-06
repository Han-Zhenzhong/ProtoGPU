# Phase 2 Development Guide: Pilot Family Migration (SHFL First)

## 1. Purpose

This document is the implementation playbook for Phase 2.

Design intent is documented in:
- docs/doc_design/instruction_extensibility/phase2_pilot_family.md

This guide adds:
1. Dependency-ordered work plan
2. Concrete file-by-file implementation targets
3. PR slicing for low-risk rollout
4. Verification gates and rollback controls

## 2. Phase 2 Goal

Demonstrate that one non-trivial instruction family can be owned by a dedicated module with no new global switch edits for that family.

Pilot family for this phase:
- SHFL

Fallback pilot only if SHFL is blocked:
- SETP

## 3. Success Criteria

Phase 2 is successful when all items below are true.

1. SHFL behavior is implemented through a dedicated family module and registry registration path.
2. SHFL no longer requires edits in global switch bodies for introducing SHFL variants.
3. Differential checks against pre-migration behavior pass.
4. Existing Tier-0 and wrapper test flows remain green.
5. New SHFL variant onboarding requires only:
- family module changes
- mapping asset changes
- family-focused tests

## 4. Constraints and Non-Goals

1. Do not remove legacy switch code paths for non-pilot ops in this phase.
2. Do not redesign global schemas in this phase.
3. Do not bulk-migrate all instruction families in this phase.
4. Keep changes additive and reversible.

## 5. Codebase Integration Points

## 5.1 Primary Files to Add

Family module layout:
- src/instruction/families/shfl/shfl_handler.h
- src/instruction/families/shfl/shfl_handler.cpp
- src/instruction/families/shfl/shfl_validator.h
- src/instruction/families/shfl/shfl_validator.cpp
- src/instruction/families/shfl/shfl_register.h
- src/instruction/families/shfl/shfl_register.cpp

Family tests:
- tests/unit/instruction_families/shfl_validator_tests.cpp
- tests/unit/instruction_families/shfl_handler_tests.cpp
- tests/unit/instruction_families/shfl_differential_tests.cpp

## 5.2 Existing Files to Modify

Runtime registration:
- src/simt/simt.cpp

Build wiring:
- CMakeLists.txt
- scripts/run_unit_tests.sh

Optional fixture updates for explicit coverage:
- tests/fixtures/ptx/
- tests/fixtures/inst_desc/

## 6. Implementation Architecture for SHFL Module

## 6.1 Module Responsibilities

1. shfl_validator:
- Validate uop arity
- Validate mode flags: exactly one of down or idx
- Validate operand type and lane constraints
- Return structured diagnostics

2. shfl_handler:
- Execute SHFL semantics only
- Use validator before execution
- Emit family-scoped counters

3. shfl_register:
- Register SHFL handler in UopHandlerRegistry
- Define display metadata for observability

## 6.2 Public Contracts

shfl_validator interface target:
- validate_shfl_uop(const MicroOp&, const WarpState&) -> optional Diagnostic

shfl_handler interface target:
- run_shfl_uop(const MicroOp&, WarpState&, ObsControl&) -> StepResult

shfl_register interface target:
- register_shfl_family(UopHandlerRegistry&, const ShflExecHooks&) -> bool

Where ShflExecHooks can host optional shared helpers if needed.

## 6.3 Diagnostics Contract

Use module prefix units.exec.shfl with family codes:
- E_SHFL_ARITY
- E_SHFL_MODE
- E_SHFL_MEMBER_MASK
- E_SHFL_LANE_RANGE
- E_SHFL_TYPE

All diagnostics should preserve function and inst_index when available.

## 6.4 Observability Contract

Counters minimum set:
- uop.exec.shfl.down
- uop.exec.shfl.idx
- uop.exec.shfl.error

Trace naming:
- metadata display name from registry remains authoritative.

## 7. Dependency-Ordered Work Packages

## 7.1 WP0: Baseline Capture

1. Capture baseline results before SHFL migration:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh with smoke_single_stream

2. Save:
- pass/fail status
- selected SHFL-related counters and traces

## 7.2 WP1: Introduce SHFL Family Module Skeleton

1. Add family directory and headers/sources.
2. Add no-op stubs with compile-time wiring.
3. Add build targets only, no behavior change.

Expected result:
- full build remains green.

## 7.3 WP2: Extract SHFL Validation Logic

1. Move SHFL-specific validation checks from global exec path into shfl_validator.
2. Keep behavior identical.
3. Add validator unit tests covering valid/invalid forms.

Expected result:
- validator test suite green
- no runtime behavior drift

## 7.4 WP3: Move SHFL Execution into shfl_handler

1. Implement SHFL semantics in shfl_handler using existing behavior as reference.
2. Keep guard/mask semantics unchanged.
3. Add handler unit tests for lane and mask edge cases.

Expected result:
- handler tests green
- baseline behavior preserved in differential checks

## 7.5 WP4: Register SHFL via shfl_register

1. Register SHFL from family module in SimtExecutor startup path.
2. Remove inline SHFL registration code from central constructor and call family register helper instead.
3. Keep fallback path for safety but avoid adding new global SHFL switch edits.

Expected result:
- SHFL registration is module-owned.

## 7.6 WP5: Differential Harness and Equivalence Gate

1. Add shfl_differential_tests comparing:
- legacy path reference behavior
- module path behavior

2. Cover:
- down mode
- idx mode
- invalid mode combinations
- boundary lanes and member masks

Expected result:
- no semantic differences unless explicitly documented.

## 7.7 WP6: Wrapper and CI Integration

1. Add new family tests to CMakeLists targets.
2. Update scripts/run_unit_tests.sh allowlist.
3. Ensure wrappers pass unchanged for non-SHFL coverage.

## 8. PR Slicing Plan

PR-1:
- Add SHFL family module skeleton and CMake wiring

PR-2:
- Add validator extraction and validator tests

PR-3:
- Add handler extraction and handler tests

PR-4:
- Add registration module and SimtExecutor integration

PR-5:
- Add differential tests and wrapper allowlist updates

PR-6:
- Cleanup docs, diagnostics catalog, and rollout notes

Each PR must remain bisectable and should avoid mixing refactor and behavior changes without tests.

## 9. Verification Matrix

## 9.1 Core Unit and Regression Tests

Run these after each major step:
- gpu-sim-inst-desc-tests
- gpu-sim-simt-tests
- gpu-sim-memory-tests
- gpu-sim-observability-contract-tests
- gpu-sim-public-api-tests
- gpu-sim-tiny-gpt2-mincov-tests

## 9.2 New Family Test Targets

Run after WP2 onward:
- gpu-sim-shfl-validator-tests
- gpu-sim-shfl-handler-tests
- gpu-sim-shfl-differential-tests

## 9.3 Wrapper and Integration

Run at phase gate:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json

## 9.4 Equivalence Rules

Pass conditions:
1. No new diagnostics for existing SHFL-supported workloads.
2. Differential tests show equivalent results to baseline.
3. Dispatch A/B check remains green for selected workloads.

## 10. Rollback Strategy

Immediate rollback path:
1. Keep SHFL legacy fallback path available during migration window.
2. Keep switch_only dispatch mode as global fallback.
3. Disable family registration call if a blocking issue appears.

Rollback should not require schema or asset rollback for non-SHFL ops.

## 11. Acceptance Checklist

1. SHFL registration and execution are module-owned.
2. No new SHFL global switch edits required for adding a SHFL variant.
3. Differential tests pass.
4. Unit and integration wrappers pass.
5. A/B dispatch comparison passes on at least one workload.
6. Documentation and diagnostics map updated.

## 12. Handoff Notes for Phase 3

When Phase 2 is complete, capture reusable migration template from SHFL:
1. folder structure
2. validator contract
3. registration pattern
4. differential test pattern

This template will be reused for subsequent family migrations and for Phase 3 de-enum work.
