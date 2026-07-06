# Phase 2 Design: Migrate One Instruction Family End-to-End

## 1. Objective

Prove extensibility by migrating one non-trivial instruction family to an isolated module using the Phase 1 registry path, with no new global switch edits.

Recommended pilot family: `SHFL` (or `SETP` as fallback).

Companion implementation playbook:
- docs/doc_design/instruction_extensibility/phase2_development.md

## 2. Why a Pilot Family

A pilot validates architecture under realistic complexity:
- modifier flags
- non-trivial lane semantics
- control and observability interaction
- multiple operand forms

Success criteria from pilot will define the template for all later instruction onboarding.

## 3. Scope

### In Scope
- Create one dedicated instruction family module.
- Move semantics, validation, and registration into that module.
- Keep PTX->IR and IR->uop forms data-driven.
- Add focused golden tests for this family.

### Out of Scope
- Bulk migration of all instructions.
- schema redesign for all assets.

## 4. Module Structure

Proposed layout:
- `src/instruction/families/shfl/`
  - `shfl_handler.cpp`
  - `shfl_validator.cpp`
  - `shfl_register.cpp`
- `tests/unit/instruction_families/shfl_*`

Responsibilities:
1. `handler`
- execution semantics only

2. `validator`
- operand arity/type/flag constraints

3. `register`
- bind `UopKey{EXEC, "SHFL"}` to handler
- expose display name and metadata

## 5. Design Details

## 5.1 PTX -> IR

No architectural change; use existing map entries.

Enhancement in this phase:
- tighten form coverage checks for pilot family.
- detect ambiguous forms earlier with clearer diagnostics.

## 5.2 IR -> UOP Descriptor

No schema break in Phase 2.

Operational contract:
- uop op string for pilot family must be canonical and module-owned (`SHFL`).
- validator in module enforces required flags (`down` xor `idx`).

## 5.3 Execution Path

Dispatch sequence:
1. registry hit on `EXEC:SHFL`
2. module validator pre-check
3. handler execution
4. standardized diagnostics and observability

No fallback edits for pilot op after migration:
- if module registration is missing, tests must fail early.

## 5.4 Diagnostics Contract for Pilot

Introduce family-scoped error prefixes:
- `E_SHFL_MODE`
- `E_SHFL_ARITY`
- `E_SHFL_MEMBER_MASK`
- `E_SHFL_LANE_RANGE`

All diagnostics include:
- module name
- code
- optional source location
- optional inst index

## 5.5 Observability Contract for Pilot

Counters minimum set:
- `uop.exec.shfl.down`
- `uop.exec.shfl.idx`
- `uop.exec.shfl.error`

Trace action naming:
- registry metadata display name is authoritative.

## 6. Test Strategy

## 6.1 Unit Tests (Family Local)

- valid down path
- valid idx path
- invalid mixed mode flags
- member mask edge cases
- boundary lane behavior

## 6.2 Integration Tests

- existing warp-reduction/collective workloads unaffected
- pilot family outputs match baseline

## 6.3 Differential Tests

- compare old switch implementation vs new module handler outputs for same inputs
- required for all pilot-supported modifiers/forms

## 7. Rollout Plan

1. Add module and register handler.
2. Run dual-path differential tests.
3. Turn pilot op to module-only in test mode (no switch path dependency).
4. Promote module-only in default path.

## 8. Risks and Mitigations

Risk: semantics drift from existing behavior.
- Mitigation: differential harness + golden vector tests.

Risk: hidden dependency on global helper functions.
- Mitigation: localize helper utilities in family namespace and expose minimal shared helpers only.

Risk: incomplete form coverage in JSON maps.
- Mitigation: add form-coverage check test against known PTX fixture set.

## 9. Deliverables

- Pilot family module with local validator and register function.
- Differential test harness.
- Family-specific docs and diagnostics list.

## 10. Exit Criteria

Phase 2 is complete when:
1. Pilot family no longer needs new global switch edits.
2. Differential tests pass against baseline behavior.
3. Pilot serves as template for next family migrations.
4. New variant onboarding for pilot requires only family module + mapping updates.
