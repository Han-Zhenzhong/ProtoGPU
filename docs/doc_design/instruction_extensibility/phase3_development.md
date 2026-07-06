# Phase 3 Development Guide: Remove Global Enum Hard Dependency and Centralize Op Resolution

## 1. Purpose

This document is the implementation playbook for Phase 3.

Design intent is documented in:
- docs/doc_design/instruction_extensibility/phase3_de_enum_and_resolution.md

This guide adds:
1. Dependency-ordered implementation steps
2. File-by-file integration points
3. PR slicing for safe rollout
4. Verification gates, rollback strategy, and exit criteria

## 2. Phase 3 Goal

Make descriptor-driven op resolution primary so that onboarding most new ops no longer requires edits to the global `MicroOpOp` enum or centralized string-to-enum parsing.

Phase 3 should keep legacy compatibility during migration:
1. enum-based paths remain available for older ops
2. migrated ops can be resolved through canonical op identity
3. dispatch and observability use the resolved canonical op string or op identity

## 3. Success Criteria

Phase 3 is successful when all items below are true.

1. Descriptor loading resolves canonical op identity through a registry-backed resolver.
2. Newly onboarded ops do not require global enum edits.
3. Dispatch and observability for migrated ops no longer depend on hard-coded enum switches.
4. Operand kind parsing is registry-driven or table-driven instead of monolithic switch-only parsing.
5. Legacy compatibility remains intact for existing workloads and tests.

## 4. Constraints and Non-Goals

1. Do not remove `MicroOpOp` entirely in this phase.
2. Do not bulk-migrate every existing op in one step.
3. Do not redesign the external runtime API.
4. Do not introduce shared-library plugin loading in this phase.
5. Keep changes additive, reversible, and bisectable.

## 5. Codebase Integration Points

## 5.1 Primary Files to Add or Modify

Core contracts and runtime resolution:
- include/gpusim/contracts.h
- include/gpusim/instruction_desc.h
- src/instruction/descriptor_registry.cpp
- src/instruction/expander.cpp

Operand parser refactor:
- src/instruction/operand_parser.cpp or equivalent parser-table module
- tests/unit/operand_parser_tests.cpp (new, if parser table is split out)

Dispatch and observability updates:
- include/gpusim/uop_registry.h
- src/instruction/uop_registry.cpp
- include/gpusim/units.h
- src/units/exec_core.cpp
- src/units/mem_unit.cpp
- src/units/control_unit.cpp
- src/simt/simt.cpp

Build and tests:
- CMakeLists.txt
- tests/unit/descriptor_resolution_tests.cpp (new)
- tests/unit/dual_representation_tests.cpp (new)
- tests/unit/uop_dispatch_bridge_tests.cpp (extend if needed)

## 5.2 Existing Baselines to Preserve

Before Phase 3 implementation, keep a baseline snapshot from:
- gpu-sim-inst-desc-tests
- gpu-sim-simt-tests
- gpu-sim-memory-tests
- gpu-sim-observability-contract-tests
- gpu-sim-public-api-tests
- gpu-sim-tiny-gpt2-mincov-tests

Recommended wrapper runs:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json

## 6. Implementation Architecture

## 6.1 Canonical Op Identity

Phase 3 introduces a canonical op identity path that is independent from the enum for migrated ops.

Recommended migration shape:
1. keep `MicroOpOp` as a compatibility field
2. add or preserve a canonical op name on descriptors and uops
3. resolve descriptor op strings through a registry-backed resolver
4. use the canonical op string or resolved id for dispatch and metadata lookup

Practical rule:
- enum remains for legacy compatibility and fallback
- canonical name or resolved id becomes primary for migrated ops

## 6.2 Descriptor Resolution Pipeline

Target loader path:
1. read JSON op string
2. canonicalize the string
3. resolve against a registry-backed catalog
4. store canonical op identity in descriptor and emitted uops
5. fail fast for unknown ops with actionable diagnostics

Compatibility rules:
1. older descriptor files may still provide enum-compatible values
2. migrated ops should not require enum edits
3. unknown or ambiguous ops should fail deterministically during load

## 6.3 Operand Parser Table

Replace or gradually split the monolithic operand parser into parser registrations keyed by operand kind string.

Initial built-in kinds should remain available:
- reg
- pred
- imm
- addr
- symbol
- special

Migration rule:
- adding a new operand kind should not require editing a giant centralized parser body once the table is in place

## 6.4 Dispatch and Observability

Dispatch target:
- use canonical op identity for migrated ops in registry lookup and handler metadata resolution

Observability target:
- display name should come from registry metadata or canonical op identity
- hard-coded enum name tables should only remain as fallback compatibility code

## 7. Dependency-Ordered Work Packages

## 7.1 WP0: Baseline Capture

1. Capture baseline results before Phase 3 changes:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh with smoke_single_stream

2. Save:
- pass/fail status
- descriptor-load diagnostics for a representative workload
- registry hit/miss counters from dispatch A/B comparison

## 7.2 WP1: Add Canonical Op Resolution Skeleton

1. Add resolver/canonicalization helpers.
2. Keep legacy enum path intact.
3. Add compile wiring only if new files are introduced.

Expected result:
- full build remains green
- no behavior drift yet

## 7.3 WP2: Move Descriptor Loading to Resolver

1. Update descriptor loading to resolve op strings through the new resolver path.
2. Preserve enum compatibility as fallback.
3. Add tests for known, unknown, and duplicate op registrations.

Expected result:
- descriptor resolution tests pass
- loaded descriptors preserve canonical identity deterministically

## 7.4 WP3: Introduce Operand Parser Table

1. Split operand parsing into parser registrations or a table-backed dispatcher.
2. Preserve existing built-in operand kinds.
3. Add focused parser tests for all built-in kinds and failure cases.

Expected result:
- operand parser tests pass
- no regression in descriptor loading or expansion

## 7.5 WP4: Make Dispatch and Observability Use Canonical Identity

1. Ensure registry lookup uses canonical op identity consistently.
2. Keep switch fallback for legacy ops.
3. Update observability name selection to use registry metadata or canonical op name.

Expected result:
- migrated ops no longer rely on enum switches for naming or dispatch

## 7.6 WP5: Dual-Representation Validation

1. Add tests that compare enum-based and canonical-resolution behavior for legacy ops.
2. Add tests that ensure migrated ops can operate without new enum edits.
3. Verify equivalence on smoke workloads.

Expected result:
- semantic equivalence preserved for legacy workloads
- new ops can be onboarded without enum edits

## 7.7 WP6: Wrapper and CI Integration

1. Update CMake targets for new tests.
2. Update unit wrapper allowlists if new test targets are added.
3. Run full wrappers after the phase is complete.

Expected result:
- wrappers remain green
- no unexpected coupling regressions

## 8. PR Slicing Plan

PR-1:
- canonical op resolution skeleton and tests

PR-2:
- descriptor loader migration and resolution tests

PR-3:
- operand parser table and parser tests

PR-4:
- dispatch and observability canonical identity updates

PR-5:
- dual-representation validation and regression checks

PR-6:
- cleanup, docs, and acceptance finalization

Each PR should remain bisectable and keep the compatibility path intact.

## 9. Verification Matrix

## 9.1 Core Unit and Regression Tests

Run after each major step:
- gpu-sim-inst-desc-tests
- gpu-sim-simt-tests
- gpu-sim-memory-tests
- gpu-sim-observability-contract-tests
- gpu-sim-public-api-tests
- gpu-sim-tiny-gpt2-mincov-tests

## 9.2 Phase 3-Specific Tests

Run after resolver and parser work lands:
- descriptor_resolution_tests
- operand_parser_tests
- dual_representation_tests

## 9.3 Wrapper and Integration

Run at phase gate:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json

## 9.4 Pass Conditions

1. Known ops resolve deterministically.
2. Unknown ops fail with actionable diagnostics.
3. Registry-first and legacy paths remain equivalent for baseline workloads.
4. No new enum edits are required for newly migrated ops.

## 10. Rollback Strategy

Immediate rollback path:
1. Keep enum compatibility path active.
2. Keep switch_only fallback path active in units.
3. Disable canonical-resolution usage for a specific migrated op if needed.

Rollback should not require broad schema rollback.

## 11. Acceptance Checklist

1. Descriptor loading resolves canonical op identity through the new resolver.
2. Newly onboarded ops no longer require global enum edits.
3. Operand parser table is in place for built-in kinds.
4. Dispatch and observability use canonical identity for migrated ops.
5. Unit and integration wrappers pass.
6. Dispatch A/B comparison passes on at least one workload.

## 12. Handoff Notes for Phase 4

When Phase 3 is complete, capture the reusable resolution template for Phase 4:
1. canonical op naming rules
2. resolver entry points
3. parser table pattern
4. validation diagnostics format

This template will be reused when fragment assets are merged at build time in Phase 4.