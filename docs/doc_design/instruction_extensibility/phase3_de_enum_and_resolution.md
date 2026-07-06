# Phase 3 Design: Remove Global Enum Hard Dependency and Centralized Op Resolution

## 1. Objective

Eliminate the mandatory global `MicroOpOp` enum dependency from instruction onboarding and make descriptor-driven op resolution primary.

## 2. Current Constraint

Today, descriptor op strings are converted to enum values in central parser code. Any new op requires enum edits plus centralized parser updates.

Phase 3 removes this as a required step.

## 3. Scope

### In Scope
- Introduce canonical op identity independent of global enum.
- Change descriptor loading to resolve op names via registry.
- Make execution dispatch work without enum cases for migrated ops.
- Decouple observability naming from enum switch.

### Out of Scope
- Full removal of enum type in one step (can be staged).
- Plugin ABI across shared libraries (optional future).

## 4. Canonical Op Identity Design

Use `OpId` as runtime-stable identity.

Proposed representation:
- `OpId` as compact integer assigned by registry at init.
- Canonical source string (`ADD`, `SHFL`, etc.) retained for diagnostics/debug.

Micro-op payload target shape:
- `kind`
- `op_id`
- `op_name` (debug/diag string)

Enum coexistence strategy:
- Keep enum as compatibility field while migration proceeds.
- Newly onboarded ops may use `op_id/op_name` only.

## 5. Descriptor Resolution Pipeline

Old path:
1. JSON `op` string
2. central string->enum parser
3. enum in micro-op

New path:
1. JSON `op` string
2. registry resolve (`resolve_or_error(kind, op_name) -> OpId`)
3. store `op_id` + canonical `op_name`
4. dispatch by `op_id`

Error behavior:
- unknown op string fails descriptor load with actionable diagnostic.
- strict mode reports nearest candidates (optional edit-distance hint).

## 6. Operand Kind Parser Decoupling

Move from monolithic `parse_operand_by_kind` logic to parser table:
- `OperandKindParserRegistry`
- key: `kind string`
- value: parser function

Benefits:
- new operand kinds can be added without editing central giant function.
- kind parsers become independently testable modules.

Compatibility:
- built-in parsers registered during init for `reg/pred/imm/addr/symbol/special`.

## 7. Dispatch and Observability Changes

Dispatch:
- primary lookup by `op_id` (or `kind+op_name` if id unavailable).
- no enum switch required for migrated instructions.

Observability:
- display name from registry metadata keyed by `op_id`.
- remove hard-coded name tables once coverage is complete.

## 8. Migration Mechanics

## 8.1 Staged Cutover

Stage A:
- dual representation (`enum + op_id`) and runtime consistency assertion.

Stage B:
- migrated ops use `op_id` only.

Stage C:
- enum use restricted to legacy compatibility layer.

## 8.2 Invariants

- every executable micro-op must have resolvable `op_id`.
- op_name canonicalization is deterministic (uppercase normalized).
- descriptor load is deterministic and fail-fast on unresolved ops.

## 9. Test Plan

1. Descriptor resolution tests
- unknown op fails
- known op resolves stable id
- duplicate op registration rejected

2. Dual-path consistency tests
- for legacy ops with enum + op_id, assert semantic equality.

3. Operand parser registry tests
- per-kind parser correctness
- unknown kind behavior

4. End-to-end tests
- baseline workloads pass under `op_id` dispatch mode.

## 10. Risks and Mitigations

Risk: mixed-mode bugs during dual representation period.
- Mitigation: runtime assertions and explicit migration metrics.

Risk: op_id instability across runs hurts logs/debug.
- Mitigation: deterministic registration order + canonical source name in logs.

Risk: startup cost from resolver setup.
- Mitigation: one-time init and immutable lookup structures.

## 11. Deliverables

- Op resolver and id assignment module.
- Descriptor load path using resolver.
- Operand parser registry.
- Dual-mode compatibility + migration assertions.

## 12. Exit Criteria

Phase 3 is complete when:
1. New ops can be added without editing global enum.
2. Descriptor load uses registry resolution as primary mechanism.
3. Dispatch and observability for migrated ops no longer depend on enum switches.
4. Legacy fallback path remains only for backward compatibility.
