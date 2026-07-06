# Phase 4 Development Guide: Fragment Instruction Assets And Build-Time Merge

## 1. Purpose

This document is the implementation playbook for Phase 4.

Design intent is documented in:
- docs/doc_design/instruction_extensibility/phase4_fragment_and_merge.md

This guide adds:
1. Dependency-ordered implementation plan
2. Concrete integration points in current build/runtime flows
3. PR slicing for low-risk rollout
4. Verification gates, rollback controls, and acceptance criteria

## 2. Phase 4 Goal

Replace direct edits to monolithic mapping assets with fragment-first authoring plus deterministic build-time merge/validation.

Target outcome:
1. developers edit family or instruction fragment files
2. merge tool generates canonical monolithic outputs
3. runtime continues loading canonical outputs without API changes

## 3. Success Criteria

Phase 4 is successful when all items below are true.

1. Fragment directories are the primary authoring surface for PTX->IR and IR->uop mappings.
2. A merge pipeline validates and emits deterministic generated outputs.
3. Generated outputs are consumed by default runtime/test paths.
4. CI fails on schema or semantic merge errors.
5. Existing workload and wrapper gates stay green.

## 4. Constraints and Non-Goals

1. Do not change runtime external CLI/API contracts in this phase.
2. Do not require runtime dynamic fragment loading.
3. Do not remove legacy monolith files in one step.
4. Keep migration additive and reversible.

## 5. Codebase Integration Points

## 5.1 Primary Files And Paths

Current runtime/default asset references:
- assets/ptx2ir/ptx64_ir_maps.json
- assets/ir2uop/ir_uop_maps.json
- src/apps/cli/main.cpp
- scripts/run_integration_tests.sh
- tests/tiny_gpt2_minimal_coverage_tests.cpp

Build orchestration:
- CMakeLists.txt
- scripts/build_all.sh
- scripts/run_unit_tests.sh

Schemas and docs:
- schemas/ptx_isa.schema.json
- schemas/inst_desc.schema.json
- assets/ptx2ir/README.md
- assets/ir2uop/README.md

Tooling area for merge utility:
- tools/generators/

## 5.2 New Asset Layout Targets

Fragment authoring layout:
- assets/ptx2ir/fragments/<family>/<instruction>.json
- assets/ir2uop/fragments/<family>/<instruction>.json

Generated outputs (do not hand-edit):
- assets/ptx2ir/ptx64_ir_maps.generated.json
- assets/ir2uop/ir_uop_maps.generated.json

Compatibility bridge in transition:
1. keep existing `.json` monolith paths usable
2. generated files become source-of-truth and are copied/symlinked or selected by config

## 6. Merge Pipeline Architecture

## 6.1 Stages

1. Discover fragment files by deterministic path ordering.
2. Parse and validate each fragment against schema.
3. Run semantic validation across all fragments.
4. Canonicalize and sort merged records.
5. Emit generated outputs and machine-readable report.

## 6.2 Semantic Validation Contract

Required checks:
1. duplicate PTX signature conflict detection
2. dangling IR operation detection
3. unresolved uop operation detection
4. ambiguity rejection for overlapping signatures

Phase 3 alignment:
- unresolved-uop checks should use canonical op-resolution rules from Phase 3

## 6.3 Determinism Contract

Pipeline must be byte-stable for identical inputs:
1. stable file discovery order
2. stable tuple sort order
3. stable JSON key ordering and formatting

## 7. Dependency-Ordered Work Packages

## 7.1 WP0: Baseline Capture

1. Capture baseline with current monolith assets:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh

2. Record:
- pass/fail status
- checksums of current monolith assets
- representative workload outputs

## 7.2 WP1: Fragment Directory Skeleton And Conventions

1. Create fragment directory tree and naming conventions.
2. Add conventions doc and examples for one family.
3. Keep runtime behavior unchanged.

Expected result:
- no behavior change
- repository has clear ownership boundaries for future edits

## 7.3 WP2: Merge Tool Skeleton (Validate/Merge/Report)

1. Implement merge tool entrypoint in tools/generators/.
2. Support commands:
- validate
- merge
- report
3. Add unit tests for tool parsing and deterministic ordering.

Expected result:
- tool can merge small fixture sets deterministically

## 7.4 WP3: Schema + Semantic Validation Hardening

1. Validate fragment shape against existing schemas.
2. Add cross-fragment semantic checks.
3. Produce actionable diagnostics with fragment file context.

Expected result:
- invalid fragment sets fail fast with precise diagnostics

## 7.5 WP4: CMake And Build Integration

1. Add CMake target to run merge before runtime/test targets.
2. Mark generated JSON as explicit build outputs.
3. Fail build when validation/merge fails.

Expected result:
- generated outputs are reproducible and available for tests by default

## 7.6 WP5: Runtime/Test Input Cutover

1. Route default CLI/test paths to generated outputs.
2. Keep compatibility switch to run with legacy monolith if needed.
3. Validate no behavior drift on smoke workloads.

Expected result:
- generated assets are default execution path

## 7.7 WP6: Wrapper/CI Alignment

1. Ensure wrappers execute merge stage (explicitly or via CMake dependencies).
2. Add merge validation checks to CI gate.
3. Add regression tests for determinism and merge report stability.

Expected result:
- CI blocks malformed or nondeterministic fragment sets

## 8. PR Slicing Plan

PR-1:
- fragment layout conventions and seed example fragments

PR-2:
- merge tool skeleton with deterministic merge on fixtures

PR-3:
- semantic validation rules and diagnostics

PR-4:
- CMake/build integration and generated output artifacts

PR-5:
- runtime/test default cutover to generated outputs + compatibility mode

PR-6:
- wrapper/CI hardening and docs finalization

Each PR should remain bisectable and avoid mixing broad content migration with toolchain refactors in one change.

## 9. Verification Matrix

## 9.1 Merge Tool Verification

1. malformed fragment detection
2. duplicate/conflict detection
3. deterministic output snapshot tests
4. report format and diagnostics quality checks

## 9.2 Runtime Regression Verification

Run after major milestones:
- gpu-sim-inst-desc-tests
- gpu-sim-simt-tests
- gpu-sim-memory-tests
- gpu-sim-observability-contract-tests
- gpu-sim-public-api-tests
- gpu-sim-tiny-gpt2-mincov-tests

## 9.3 Wrapper And Integration Verification

Phase gate runs:
- scripts/run_unit_tests.sh
- scripts/run_integration_tests.sh
- scripts/compare_dispatch_modes.sh build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json

## 9.4 Pass Conditions

1. Generated outputs are deterministic across repeated runs.
2. No schema/semantic merge errors on baseline assets.
3. Runtime behavior with generated assets matches baseline expectations.
4. Wrapper and integration gates remain green.

## 10. Rollback Strategy

Immediate rollback path:
1. switch runtime/test inputs back to legacy monolith files
2. keep merge tool optional until stability is confirmed
3. preserve generated outputs for debugging but do not gate critical pipelines on them

Rollback must not require deleting fragment authoring files.

## 11. Acceptance Checklist

1. Fragment layout and conventions are documented and used.
2. Merge tool supports validate/merge/report and is deterministic.
3. CMake/build pipeline generates and uses merged outputs.
4. Semantic validations prevent ambiguous or dangling definitions.
5. Unit/integration wrappers pass with generated assets.
6. Compatibility fallback path is documented and tested.

## 12. Handoff Notes

After Phase 4 signoff, capture reusable onboarding template:
1. how to add a new fragment pair
2. required semantic checks for review
3. expected generated diff shape
4. required verification commands before merge

This template should become the standard instruction-onboarding workflow.