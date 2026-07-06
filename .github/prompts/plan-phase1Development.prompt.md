## Plan: Phase 1 Development Execution

Implement registry-first uop dispatch with switch fallback in additive, reversible slices. The approach minimizes regression risk by introducing contracts and registry plumbing first, then enabling hybrid dispatch behind config gating, and validating equivalence in both modes.

**Steps**
1. Phase A: Baseline and guardrails.
2. Capture baseline outputs for unit and integration subsets before touching execution flow.
3. Confirm rollback control contract: switch_only must remain functional throughout the entire phase.
4. Phase B: Contract and config primitives (depends on 1).
5. Add dispatch mode enum and config field parsing in [include/gpusim/simt.h](include/gpusim/simt.h) and [src/runtime/runtime.cpp](src/runtime/runtime.cpp).
6. Extend config parse tests in [tests/unit/config_parse_tests.cpp](tests/unit/config_parse_tests.cpp) for switch_only and registry_first behavior.
7. Add op_name field to MicroOp in [include/gpusim/contracts.h](include/gpusim/contracts.h) and ensure zero behavior change by keeping existing enum path authoritative.
8. Phase C: Registry module introduction (depends on 5-7).
9. Introduce registry API in [include/gpusim/uop_registry.h](include/gpusim/uop_registry.h) and implementation in [src/instruction/uop_registry.cpp](src/instruction/uop_registry.cpp).
10. Implement immutable-after-freeze semantics and duplicate registration protection.
11. Add focused unit tests in [tests/unit/uop_registry_tests.cpp](tests/unit/uop_registry_tests.cpp), and wire target in [CMakeLists.txt](CMakeLists.txt).
12. Phase D: Plumbing op_name through descriptor/expander (depends on 7, parallel with 9-11).
13. Populate canonical op_name at descriptor parse/expansion boundaries in [src/instruction/descriptor_registry.cpp](src/instruction/descriptor_registry.cpp) and [src/instruction/expander.cpp](src/instruction/expander.cpp).
14. Add compatibility fallback mapping enum-to-name so legacy descriptors still behave deterministically.
15. Extend descriptor tests in [tests/unit/inst_desc_registry_tests.cpp](tests/unit/inst_desc_registry_tests.cpp) to assert op_name propagation.
16. Phase E: Hybrid dispatch bridge in execution units (depends on 9-15).
17. Inject optional registry dependency and dispatch mode into unit contracts in [include/gpusim/units.h](include/gpusim/units.h).
18. Integrate registry-first lookup with switch fallback in [src/units/exec_core.cpp](src/units/exec_core.cpp), [src/units/mem_unit.cpp](src/units/mem_unit.cpp), and [src/units/control_unit.cpp](src/units/control_unit.cpp).
19. Emit miss counters uop.dispatch.registry_miss.exec, uop.dispatch.registry_miss.mem, uop.dispatch.registry_miss.ctrl when fallback is used.
20. Add bridge tests in [tests/unit/uop_dispatch_bridge_tests.cpp](tests/unit/uop_dispatch_bridge_tests.cpp) and CMake wiring in [CMakeLists.txt](CMakeLists.txt).
21. Phase F: Runtime wiring and observability mapping (depends on 17-20).
22. Construct and register built-in handlers at SimtExecutor bring-up in [src/simt/simt.cpp](src/simt/simt.cpp) and freeze registry before execution begins.
23. Route uop display naming through registry metadata first, with enum-based fallback for compatibility.
24. Add observability fallback counter uop.dispatch.name_fallback for visibility during migration.
25. Phase G: Verification and release gate (depends on 22-24).
26. Run targeted tests first: gpu-sim-config-parse-tests, gpu-sim-inst-desc-tests, gpu-sim-simt-tests, gpu-sim-memory-tests, gpu-sim-observability-contract-tests, gpu-sim-public-api-tests.
27. Run regression coverage: gpu-sim-tiny-gpt2-mincov-tests and existing unit/integration wrappers from [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) and [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh).
28. Execute the same matrix under both dispatch modes and compare completion, diagnostics, and counters excluding new registry telemetry.
29. Apply performance guardrail: registry_first should stay within 5 percent overhead vs switch_only on tiny-gpt2-mincov plus one stream smoke workload.
30. Phase H: Rollout and rollback readiness (depends on 26-29).
31. Keep registry_first as target default only after equivalence and perf gates are green.
32. Preserve immediate rollback by setting sim.uop_dispatch_mode to switch_only in active config assets such as [assets/sim_configs/sim_simple_config.json](assets/sim_configs/sim_simple_config.json).

**Relevant files**
- [include/gpusim/contracts.h](include/gpusim/contracts.h) — add MicroOp.op_name field and compatibility expectations.
- [include/gpusim/simt.h](include/gpusim/simt.h) — add UopDispatchMode in SimConfig.
- [include/gpusim/units.h](include/gpusim/units.h) — extend unit constructors and injected registry references.
- [include/gpusim/uop_registry.h](include/gpusim/uop_registry.h) — new registry contracts, key, handler type, metadata.
- [src/instruction/uop_registry.cpp](src/instruction/uop_registry.cpp) — registry internals and freeze semantics.
- [src/runtime/runtime.cpp](src/runtime/runtime.cpp) — parse dispatch mode from app config.
- [src/instruction/descriptor_registry.cpp](src/instruction/descriptor_registry.cpp) — op_name capture and compatibility mapping.
- [src/instruction/expander.cpp](src/instruction/expander.cpp) — pass canonical op_name into emitted MicroOp.
- [src/units/exec_core.cpp](src/units/exec_core.cpp) — registry-first execution bridge.
- [src/units/mem_unit.cpp](src/units/mem_unit.cpp) — registry-first memory bridge.
- [src/units/control_unit.cpp](src/units/control_unit.cpp) — registry-first control bridge.
- [src/simt/simt.cpp](src/simt/simt.cpp) — handler registration lifecycle and uop naming path.
- [tests/unit/config_parse_tests.cpp](tests/unit/config_parse_tests.cpp) — dispatch mode parsing tests.
- [tests/unit/inst_desc_registry_tests.cpp](tests/unit/inst_desc_registry_tests.cpp) — op_name propagation tests.
- [tests/unit/uop_registry_tests.cpp](tests/unit/uop_registry_tests.cpp) — new registry behavior tests.
- [tests/unit/uop_dispatch_bridge_tests.cpp](tests/unit/uop_dispatch_bridge_tests.cpp) — bridge and fallback tests.
- [CMakeLists.txt](CMakeLists.txt) — add new sources and test targets.

**Verification**
1. Build and run targeted tests in both switch_only and registry_first modes.
2. Run wrappers [scripts/run_unit_tests.sh](scripts/run_unit_tests.sh) and [scripts/run_integration_tests.sh](scripts/run_integration_tests.sh) with unchanged allowlists.
3. Compare outputs across modes for functional equivalence: completion, diagnostics, and key counters.
4. Confirm fallback counters are nonzero only where expected during migration.
5. Confirm rollback by forcing switch_only and reproducing baseline behavior.

**Decisions**
- Included: additive contracts, registry module, hybrid dispatch, runtime wiring, and observability bridging.
- Excluded: enum removal, schema redesign, and per-family modular migration (Phase 2+).
- Dependency boundary decision: uop registry API should use forward declarations for WarpState and ObsControl to avoid cyclic header coupling.

**Further Considerations**
1. Recommendation: keep registry handler implementations as adapters over extracted shared per-op helpers to prevent semantic drift between registry and switch paths.
2. Recommendation: treat new registry tests as required merge gates before enabling registry_first by default in shared configs.
