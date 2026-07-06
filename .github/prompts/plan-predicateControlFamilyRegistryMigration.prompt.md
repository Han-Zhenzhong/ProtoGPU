## Plan: Predicate/Control Family Registry Migration

Migrate SETP, BRA, and RET to a dedicated family-owned registry path (validator + handler + register), preserve behavioral parity and rollback safety, and ensure future variants in this family do not require new central switch edits.

**Steps**
1. Phase A: Baseline and guardrails.
2. Capture baseline artifacts using [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh), [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh), and [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh).
3. Record baseline diagnostics/counters for SETP, BRA, and RET for parity comparison.
4. Phase B: Family module skeleton (depends on 1-3).
5. Add module files under [src/instruction/families/predicate_control](src/instruction/families/predicate_control): validator/handler/register headers and sources.
6. Wire new sources in [CMakeLists.txt](CMakeLists.txt) with no behavior change.
7. Phase C: Validation extraction (depends on 5-6).
8. Move SETP/BRA/RET arity/type/target checks from central paths into predicate_control_validator while preserving current diagnostic behavior.
9. Add validator tests in [tests/unit/instruction_families/predicate_control_validator_tests.cpp](tests/unit/instruction_families/predicate_control_validator_tests.cpp).
10. Phase D: Handler semantics migration (depends on 8-9).
11. Implement SETP/BRA/RET semantics in predicate_control_handler with parity to current behavior.
12. Add handler tests in [tests/unit/instruction_families/predicate_control_handler_tests.cpp](tests/unit/instruction_families/predicate_control_handler_tests.cpp).
13. Phase E: Registry ownership and runtime wiring (depends on 11-12).
14. Register canonical keys EXEC:SETP, CTRL:BRA, CTRL:RET via predicate_control_register and invoke registration from [src/simt/simt.cpp](src/simt/simt.cpp).
15. Keep switch fallback active as safety and avoid adding new central switch logic for this family.
16. Phase F: Differential parity gate (depends on 14-15).
17. Add differential suite in [tests/unit/instruction_families/predicate_control_differential_tests.cpp](tests/unit/instruction_families/predicate_control_differential_tests.cpp) comparing legacy and family-module behavior.
18. Cover valid forms, invalid forms, and control-flow edge cases.
19. Phase G: Wrapper and CI alignment (depends on 17-18).
20. Add family test targets in [CMakeLists.txt](CMakeLists.txt).
21. Update allowlist in [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh).
22. Execute phase gate suites and preserve artifacts for signoff.

**Relevant files**
- [docs/doc_design/instruction_extensibility/predicate_control_family_design.md](docs/doc_design/instruction_extensibility/predicate_control_family_design.md) — design reference.
- [docs/doc_design/instruction_extensibility/predicate_control_family_development.md](docs/doc_design/instruction_extensibility/predicate_control_family_development.md) — implementation playbook.
- [src/instruction/families/predicate_control](src/instruction/families/predicate_control) — family module location.
- [src/simt/simt.cpp](src/simt/simt.cpp) — family registration invocation.
- [src/units/exec_core.cpp](src/units/exec_core.cpp) — SETP reference behavior.
- [src/units/control_unit.cpp](src/units/control_unit.cpp) — BRA/RET reference behavior.
- [tests/unit/instruction_families](tests/unit/instruction_families) — family tests.
- [CMakeLists.txt](CMakeLists.txt) — source and test target wiring.
- [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) — wrapper allowlist.
- [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh) — integration gate.
- [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh) — dispatch mode equivalence gate.

**Verification**
1. Run core suites: gpu-sim-inst-desc-tests, gpu-sim-simt-tests, gpu-sim-memory-tests, gpu-sim-observability-contract-tests, gpu-sim-public-api-tests, gpu-sim-tiny-gpt2-mincov-tests.
2. Run family suites: gpu-sim-predicate-control-validator-tests, gpu-sim-predicate-control-handler-tests, gpu-sim-predicate-control-differential-tests.
3. Run wrappers: [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) and [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh).
4. Run mode equivalence: [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh) build assets/workloads/smoke_single_stream.json assets/sim_configs/sim_simple_config.json.
5. Require baseline-equivalent outcomes for SETP/BRA/RET differential vectors before signoff.

**Decisions**
- Included scope: predicate/control family module migration, registry ownership wiring, differential parity checks, wrapper/CI alignment.
- Excluded scope: other family migrations, schema redesign, enum removal, runtime ABI changes.
- Rollout policy: keep fallback path during migration; promote module-owned path only after all gates are green.
