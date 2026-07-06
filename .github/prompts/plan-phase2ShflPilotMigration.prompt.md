## Plan: Phase 2 SHFL Pilot Migration

Migrate SHFL into a dedicated family module using the Phase 1 registry path, prove behavioral equivalence against current behavior, and establish a reusable template for future instruction-family migrations.

**Steps**
1. Phase A: Baseline and guardrails.
2. Capture baseline outputs before migration using [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh), [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh), and [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh).
3. Record SHFL-relevant counters and trace snapshots from baseline runs as comparison artifacts.
4. Phase B: Introduce SHFL family module skeleton (depends on 1-3).
5. Add module files: [src/instruction/families/shfl/shfl_handler.h](src/instruction/families/shfl/shfl_handler.h), [src/instruction/families/shfl/shfl_handler.cpp](src/instruction/families/shfl/shfl_handler.cpp), [src/instruction/families/shfl/shfl_validator.h](src/instruction/families/shfl/shfl_validator.h), [src/instruction/families/shfl/shfl_validator.cpp](src/instruction/families/shfl/shfl_validator.cpp), [src/instruction/families/shfl/shfl_register.h](src/instruction/families/shfl/shfl_register.h), [src/instruction/families/shfl/shfl_register.cpp](src/instruction/families/shfl/shfl_register.cpp).
6. Wire new sources in [CMakeLists.txt](CMakeLists.txt) with no behavior changes yet.
7. Phase C: Move SHFL validation into family validator (depends on 5-6).
8. Extract SHFL arity/type/mode checks from [src/units/exec_core.cpp](src/units/exec_core.cpp) into family validator with diagnostics E_SHFL_ARITY, E_SHFL_MODE, E_SHFL_MEMBER_MASK, E_SHFL_LANE_RANGE, E_SHFL_TYPE.
9. Add validator tests in [tests/unit/instruction_families/shfl_validator_tests.cpp](tests/unit/instruction_families/shfl_validator_tests.cpp).
10. Phase D: Move SHFL execution semantics into family handler (depends on 8-9).
11. Implement SHFL execution in family handler and keep behavior equivalent to current path for down/idx modes.
12. Add handler tests in [tests/unit/instruction_families/shfl_handler_tests.cpp](tests/unit/instruction_families/shfl_handler_tests.cpp) for lane/mask boundaries and error cases.
13. Phase E: Registry ownership and central wiring (depends on 11-12).
14. Register EXEC:SHFL from family register module and call it from [src/simt/simt.cpp](src/simt/simt.cpp).
15. Keep fallback safety path available but avoid adding any new SHFL logic in global switch blocks.
16. Phase F: Differential equivalence harness (depends on 14-15).
17. Add differential tests in [tests/unit/instruction_families/shfl_differential_tests.cpp](tests/unit/instruction_families/shfl_differential_tests.cpp) that compare migrated behavior with baseline reference vectors.
18. Include cases for down, idx, invalid mode combinations, and member-mask edge boundaries.
19. Phase G: Wrapper and CI alignment (depends on 17-18).
20. Add new family test targets in [CMakeLists.txt](CMakeLists.txt).
21. Update allowlists in [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) to include new SHFL family tests.
22. Phase H: Verification gate and rollout decision (depends on 20-21).
23. Run core suites: gpu-sim-inst-desc-tests, gpu-sim-simt-tests, gpu-sim-memory-tests, gpu-sim-observability-contract-tests, gpu-sim-public-api-tests, gpu-sim-tiny-gpt2-mincov-tests.
24. Run new SHFL suites: gpu-sim-shfl-validator-tests, gpu-sim-shfl-handler-tests, gpu-sim-shfl-differential-tests.
25. Re-run wrappers: [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh), [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh), [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh).
26. Promote Phase 2 complete only if SHFL differential results are equivalent and no integration regressions appear.

**Relevant files**
- [docs/doc_design/instruction_extensibility/phase2_pilot_family.md](docs/doc_design/instruction_extensibility/phase2_pilot_family.md) — Phase 2 design reference.
- [docs/doc_design/instruction_extensibility/phase2_development.md](docs/doc_design/instruction_extensibility/phase2_development.md) — implementation playbook reference.
- [src/instruction/families/shfl/shfl_handler.h](src/instruction/families/shfl/shfl_handler.h) — family execution contract.
- [src/instruction/families/shfl/shfl_handler.cpp](src/instruction/families/shfl/shfl_handler.cpp) — SHFL execution semantics.
- [src/instruction/families/shfl/shfl_validator.h](src/instruction/families/shfl/shfl_validator.h) — SHFL validation contract.
- [src/instruction/families/shfl/shfl_validator.cpp](src/instruction/families/shfl/shfl_validator.cpp) — SHFL validation logic.
- [src/instruction/families/shfl/shfl_register.h](src/instruction/families/shfl/shfl_register.h) — registry registration API.
- [src/instruction/families/shfl/shfl_register.cpp](src/instruction/families/shfl/shfl_register.cpp) — registration implementation.
- [src/simt/simt.cpp](src/simt/simt.cpp) — family registration invocation.
- [src/units/exec_core.cpp](src/units/exec_core.cpp) — source of extracted SHFL logic.
- [tests/unit/instruction_families/shfl_validator_tests.cpp](tests/unit/instruction_families/shfl_validator_tests.cpp) — validator coverage.
- [tests/unit/instruction_families/shfl_handler_tests.cpp](tests/unit/instruction_families/shfl_handler_tests.cpp) — handler coverage.
- [tests/unit/instruction_families/shfl_differential_tests.cpp](tests/unit/instruction_families/shfl_differential_tests.cpp) — equivalence coverage.
- [CMakeLists.txt](CMakeLists.txt) — source and test target wiring.
- [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) — wrapper allowlist updates.

**Verification**
1. Compile and run all core tests plus SHFL family tests after each phase milestone.
2. Run differential SHFL suite and require equivalence to baseline vectors for down/idx and edge cases.
3. Run wrappers and A/B dispatch comparison script at phase gate to ensure no regressions.
4. Validate observability counters for SHFL remain stable except expected family-scoped additions.

**Decisions**
- Included scope: SHFL-only family migration, validator/handler/register extraction, differential harness, wrapper integration.
- Excluded scope: non-SHFL family migration, enum removal, schema redesign, or broad runtime architecture changes.
- Fallback policy: keep global fallback behavior available during migration to preserve rollback safety.

**Further Considerations**
1. If SHFL extraction reveals hidden helper coupling in [src/units/exec_core.cpp](src/units/exec_core.cpp), extract shared helpers into a neutral internal utility file to avoid duplicating semantics.
2. If SHFL turns out too coupled in one slice, stage validator and handler extraction in separate PRs before switching ownership in registration.
