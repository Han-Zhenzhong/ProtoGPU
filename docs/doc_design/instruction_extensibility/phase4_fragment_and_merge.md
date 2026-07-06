# Phase 4 Design: Fragment Instruction Assets and Build-Time Merge Pipeline

## 1. Objective

Replace monolithic PTX->IR and IR->uop JSON assets with per-instruction (or per-family) fragments plus deterministic build-time merge and validation.

This makes instruction onboarding independent at code structure and asset ownership levels.

## 2. Problem Statement

Monolithic asset files create:
- high merge conflict rates
- weak ownership boundaries
- difficult review scope isolation
- accidental regressions from unrelated edits

## 3. Scope

### In Scope
- Define fragment directory layout and naming conventions.
- Implement merge tool generating canonical runtime assets.
- Add schema and semantic validation in merge pipeline.
- Integrate merge in CMake/build/test flows.

### Out of Scope
- Runtime dynamic loading of fragments (build-time only in this phase).
- Changing frontend/runtime external APIs.

## 4. Asset Ownership Model

## 4.1 Proposed Layout

- `assets/ptx2ir/fragments/<family>/<instruction>.json`
- `assets/ir2uop/fragments/<family>/<instruction>.json`

Optional metadata file per family:
- `assets/instruction_families/<family>/manifest.json`

Ownership rule:
- One instruction PR should ideally touch only one family folder and generated outputs.

## 4.2 Canonical Generated Outputs

Generated files (do not hand edit):
- `assets/ptx2ir/ptx64_ir_maps.generated.json`
- `assets/ir2uop/ir_uop_maps.generated.json`

Compatibility option:
- keep existing filenames as symlink/copy targets during transition.

## 5. Merge Pipeline Design

Pipeline stages:
1. discover fragments
2. schema validation (per fragment)
3. semantic validation (cross-fragment)
4. deterministic sort/canonicalize
5. conflict detection
6. emit generated outputs
7. produce merge report

## 5.1 Semantic Validation Rules

1. duplicate signature detection
- forbid duplicate PTX signatures mapping to different IR ops unless explicitly version-scoped.

2. dangling IR op detection
- every IR op used in ptx2ir must have at least one ir2uop descriptor entry.

3. unresolved uop op detection
- every uop op string must resolve in handler registry catalog.

4. ambiguity guard
- reject forms that would create ambiguous runtime mapping.

## 5.2 Determinism Guarantees

- stable ordering by tuple keys
- canonical key ordering in JSON object serialization
- normalized case for op names and operand kinds

Goal:
- running merge repeatedly yields byte-identical outputs if inputs unchanged.

## 6. Tooling and Build Integration

## 6.1 Merge Tool

Add a merge utility (script or small C++ tool) with commands:
- `validate`
- `merge`
- `report`

## 6.2 CMake Integration

- add target to generate merged assets before tests/sim binaries.
- make generated files explicit build outputs.
- fail build on validation errors.

## 6.3 Developer Workflow

1. add or edit fragment(s)
2. run merge target
3. inspect generated diff
4. run tests

## 7. Versioning and Compatibility

Transitional compatibility modes:
- `legacy_monolith`
- `generated_monolith`

Default in Phase 4 should be `generated_monolith` once stable.

Backward compatibility policy:
- external runtime API does not change in this phase.

## 8. Testing Strategy

1. unit tests for merge tool
- malformed fragment detection
- duplicate conflict detection
- deterministic output checks

2. integration tests
- generated assets load successfully in runtime
- key workload suites pass with generated assets

3. golden tests
- expected generated JSON snapshots for known fragment sets

## 9. Risks and Mitigations

Risk: generated file churn in PRs.
- Mitigation: deterministic ordering and formatting.

Risk: fragmented ownership still leaks through shared signatures.
- Mitigation: strict semantic checks and family manifests.

Risk: build complexity increase.
- Mitigation: single clear merge target and concise diagnostics.

## 10. Deliverables

- Fragment directory structure and conventions doc.
- Merge/validate/report tool.
- CMake integration target.
- Generated asset artifacts and migration instructions.

## 11. Exit Criteria

Phase 4 is complete when:
1. new instruction onboarding no longer requires editing monolithic mapping assets directly.
2. build-time merge is deterministic and enforced in CI.
3. semantic validations prevent ambiguous/dangling instruction definitions.
4. core workloads pass using generated merged assets only.
