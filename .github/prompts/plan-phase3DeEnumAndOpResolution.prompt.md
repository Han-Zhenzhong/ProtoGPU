## Plan: Phase 3 De-Enum And Op Resolution

Primary objective: make canonical op resolution the default onboarding path so new ops can be added without global enum edits, while preserving compatibility and rollback safety during migration.

**Steps**
1. Phase A: Baseline freeze and compatibility guardrails.
2. Capture baseline artifacts with [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh), [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh), and [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh).
3. Record baseline diagnostics and observability counters from registry-first and switch-only runs for later equivalence checks.
4. Phase B: Canonical identity scaffolding (depends on 1-3).
5. Extend micro-op and descriptor contracts to carry canonical op identity while keeping enum compatibility in [include/gpusim/contracts.h](include/gpusim/contracts.h) and [include/gpusim/instruction_desc.h](include/gpusim/instruction_desc.h).
6. Add resolver primitives and canonicalization helpers in [include/gpusim/uop_registry.h](include/gpusim/uop_registry.h) and [src/instruction/uop_registry.cpp](src/instruction/uop_registry.cpp).
7. Phase C: Descriptor loader migration (depends on 5-6).
8. Move descriptor loading to resolve op strings through canonical resolution in [src/instruction/descriptor_registry.cpp](src/instruction/descriptor_registry.cpp).
9. Keep legacy enum fallback path active for backward compatibility during cutover.
10. Add dedicated descriptor-resolution tests and wire targets in [CMakeLists.txt](CMakeLists.txt).
11. Phase D: Operand parser decoupling (parallel with late step 10 after basic resolver compile is green).
12. Split monolithic operand-kind parsing into a parser-table or registry model in instruction parsing modules rooted at [src/instruction/descriptor_registry.cpp](src/instruction/descriptor_registry.cpp).
13. Add parser behavior tests for reg, pred, imm, addr, symbol, and special kinds, plus unknown-kind diagnostics.
14. Phase E: Dispatch and observability cutover (depends on 8-13).
15. Update unit dispatch lookup to prefer canonical identity in [src/units/exec_core.cpp](src/units/exec_core.cpp), [src/units/mem_unit.cpp](src/units/mem_unit.cpp), and [src/units/control_unit.cpp](src/units/control_unit.cpp).
16. Update event naming and metadata resolution in [src/simt/simt.cpp](src/simt/simt.cpp) to use registry metadata or canonical op identity first.
17. Keep switch fallback and miss counters active as rollback/safety mechanisms.
18. Phase F: Dual-representation validation and hardening (depends on 15-17).
19. Add dual-representation consistency tests that assert canonical and enum-backed behavior are equivalent for legacy ops.
20. Add no-new-enum-edit onboarding test coverage for at least one migrated op path.
21. Run dispatch A/B equivalence checks and verify diagnostic parity on smoke workloads.
22. Phase G: Wrapper and CI alignment (depends on 19-21).
23. Add new Phase 3 test targets to [CMakeLists.txt](CMakeLists.txt).
24. Update unit wrapper allowlists in [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh).
25. Execute phase gate suites and preserve artifacts for signoff.

**Relevant files**
- [docs/doc_design/instruction_extensibility/phase3_de_enum_and_resolution.md](docs/doc_design/instruction_extensibility/phase3_de_enum_and_resolution.md) — Phase 3 design reference.
- [docs/doc_design/instruction_extensibility/phase3_development.md](docs/doc_design/instruction_extensibility/phase3_development.md) — implementation playbook reference.
- [include/gpusim/contracts.h](include/gpusim/contracts.h) — micro-op contract and compatibility fields.
- [include/gpusim/instruction_desc.h](include/gpusim/instruction_desc.h) — descriptor and expansion contracts.
- [include/gpusim/uop_registry.h](include/gpusim/uop_registry.h) — canonical naming and registry interfaces.
- [src/instruction/uop_registry.cpp](src/instruction/uop_registry.cpp) — canonicalization and registry internals.
- [src/instruction/descriptor_registry.cpp](src/instruction/descriptor_registry.cpp) — descriptor load and op resolution.
- [src/units/exec_core.cpp](src/units/exec_core.cpp) — exec dispatch bridge and fallback.
- [src/units/mem_unit.cpp](src/units/mem_unit.cpp) — mem dispatch bridge and fallback.
- [src/units/control_unit.cpp](src/units/control_unit.cpp) — ctrl dispatch bridge and fallback.
- [src/simt/simt.cpp](src/simt/simt.cpp) — observability naming and runtime integration.
- [CMakeLists.txt](CMakeLists.txt) — new test target wiring.
- [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) — unit wrapper allowlist updates.
- [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh) — integration gate.
- [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh) — mode-equivalence gate.

**Verification**
1. Run core suites after each major phase slice: gpu-sim-inst-desc-tests, gpu-sim-simt-tests, gpu-sim-memory-tests, gpu-sim-observability-contract-tests, gpu-sim-public-api-tests, gpu-sim-tiny-gpt2-mincov-tests.
2. Run new phase-specific suites: descriptor-resolution tests, operand-parser tests, dual-representation tests.
3. Run wrappers: [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) and [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh).
4. Run A/B mode check with [scripts/compare_dispatch_modes.sh](scripts/compare_dispatch_modes.sh) and require normalized stats and action histograms to remain equivalent unless explicitly approved.
5. Confirm unknown op and unknown operand-kind diagnostics are deterministic and actionable.

**Decisions**
- Included scope: canonical op resolution, descriptor loader migration, operand parser decoupling, dispatch and observability cutover, dual-representation verification.
- Excluded scope: full enum removal, plugin ABI changes, full-family bulk migrations.
- Rollout policy: preserve switch-only fallback and enum compatibility path until Phase 3 signoff is complete.
- Sequencing policy: Phase 3 may proceed before additional family migrations, provided compatibility checks and fallback paths remain intact.

**Further Considerations**
1. If op-identity stability across runs becomes noisy, enforce deterministic resolver registration order before expanding coverage.
2. If parser-table refactor creates high churn, split parser migration by operand-kind groups to keep PRs bisectable.
3. If observability naming drifts during cutover, gate on a focused trace-snapshot contract test before broad CI promotion.
