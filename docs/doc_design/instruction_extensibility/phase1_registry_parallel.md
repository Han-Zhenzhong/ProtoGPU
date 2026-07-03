# Phase 1 Design: Introduce Uop Handler Registry in Parallel

## 1. Objective

Build a new registry-based uop dispatch path while preserving the current enum/switch-based execution path as fallback.

This phase must be behavior-preserving and low risk.

Companion implementation playbook:
- docs/doc_design/instruction_extensibility/phase1_development.md

## 2. Problem Statement

Today, adding a new uop operation requires edits in multiple centralized locations:
- op enum definition
- descriptor parser string-to-enum conversion
- dispatch switches in multiple units
- uop name conversion for observability

Even though PTX->IR and IR->uop maps are JSON-driven, execution binding is still hard-coded globally.

## 3. Scope

### In Scope
- Introduce a `UopHandlerRegistry` abstraction.
- Add registry-backed dispatch path for Exec/Mem/Control units.
- Keep existing switch dispatch as fallback for all existing ops.
- Add observability naming through registry metadata.
- Add config flag to enable/disable registry-first dispatch.

### Out of Scope
- Removing enum types.
- Changing instruction descriptor JSON schema.
- Migrating all instructions to per-module ownership.

## 4. High-Level Architecture

## 4.1 New Core Concepts

1. `UopKey`
- Canonical key used for dispatch.
- Shape: `{kind, op_name}` where `kind in {EXEC, MEM, CTRL}` and `op_name` is uppercase string.

2. `UopHandlerFn`
- Function object that executes one uop.
- Signature conceptually:
  - input: `(const MicroOp&, WarpState&, ObsControl&)`
  - output: `StepResult`

3. `UopHandlerRegistry`
- Global immutable runtime registry after init.
- Supports:
  - `register_handler(UopKey, UopHandlerFn, metadata)`
  - `lookup(UopKey) -> handler`
  - `uop_display_name(UopKey) -> string`

4. `UopHandlerMetadata`
- Fields:
  - `display_name`
  - `category` (`exec|mem|ctrl`)
  - `version_tag` (optional)

## 4.2 Dispatch Flow (Registry-First, Switch-Fallback)

1. Build uop key from current micro-op.
2. Try registry lookup.
3. If found, execute handler.
4. If not found, execute existing switch branch.
5. Emit telemetry counter when fallback path is used.

## 5. Detailed Design

## 5.1 Data Model Additions

Add to micro-op representation (non-breaking additive fields):
- `op_name` (string): canonical operation name from descriptor (`ADD`, `LD`, etc.).

Compatibility rule:
- Existing `op` enum remains mandatory in Phase 1.
- `op_name` is derived from existing enum by converter if descriptor does not set it.

## 5.2 Registry Ownership and Initialization

Initialization at runtime startup:
1. Construct registry.
2. Register built-in handlers for all currently supported operations.
3. Freeze registry (read-only) before simulation execution begins.

Thread safety strategy:
- Writes only during initialization.
- Reads lock-free after freeze.

## 5.3 Unit Integration Plan

1. `ExecCore::step`
- Pre-switch registry dispatch.
- On miss, continue into current switch.

2. `MemUnit::step`
- Same strategy as ExecCore.

3. `ControlUnit::step`
- Same strategy as ExecCore.

4. `simt` observability
- Replace hard-coded name switch with registry metadata lookup.
- On missing metadata, keep old name mapper fallback.

## 5.4 Failure Semantics

If registry handler throws or returns error:
- Convert to `Diagnostic` in unit module namespace (`units.exec`, `units.mem`, `units.ctrl`).
- Do not silently fallback when a handler exists but fails.

If registry lookup misses:
- fallback to switch path
- increment counter: `uop.dispatch.registry_miss`

## 5.5 Config Knobs

Add config option:
- `instruction.dispatch_mode`
  - `switch_only`
  - `registry_first` (default in Phase 1)

## 6. Compatibility and Migration

Backward compatibility guarantees:
- Existing descriptor files continue to work unchanged.
- Existing unit tests should pass without modification.

Incremental migration policy:
- Register handlers one by one in code while preserving switch behavior.
- No behavior change is accepted unless explicitly documented.

## 7. Test Plan

1. Unit tests for registry
- duplicate registration rejection
- missing handler lookup behavior
- freeze-after-init immutability

2. Unit tests for dispatch bridge
- registry hit path executes handler
- registry miss path falls back to switch
- registry failure returns deterministic diagnostic

3. Integration tests
- Run current baseline suites with `switch_only` and `registry_first`.
- Assert identical functional outputs.

4. Observability tests
- verify uop action names preserved
- verify `registry_miss` counter behavior

## 8. Risks and Mitigations

Risk: subtle divergence between switch and handler implementations.
- Mitigation: initially register adapter handlers that call switch logic, then split later.

Risk: startup order bugs.
- Mitigation: explicit init stage and freeze state assertion before kernel run.

Risk: perf overhead of map lookup.
- Mitigation: use compact key hashing and immutable hash map; benchmark once enabled.

## 9. Deliverables

- New registry module with tests.
- Unit integrations with fallback.
- Config flag.
- Metrics + docs.

## 10. Exit Criteria

Phase 1 is complete when:
1. `registry_first` is production default.
2. No regressions in existing test suites.
3. Fallback miss ratio is measurable and near zero for covered ops.
4. No mandatory edits to global switch for adding registered ops in this phase path.
