# Instruction Extensibility Refactor - Phase Design Docs

This folder contains detailed design documents for the 4-phase refactor plan to make PTX -> IR -> uop instruction onboarding significantly less coupled.

## Documents

1. [Phase 1 - Introduce Uop Handler Registry in Parallel](phase1_registry_parallel.md)
2. [Phase 1 - Development Guide](phase1_development.md)
3. [Phase 2 - Migrate One Instruction Family End-to-End](phase2_pilot_family.md)
4. [Phase 2 - Development Guide](phase2_development.md)
5. [Phase 3 - Remove Global Enum Hard Dependency](phase3_de_enum_and_resolution.md)
6. [Phase 3 - Development Guide](phase3_development.md)
7. [Phase 4 - Fragment Instruction Assets + Build-Time Merge](phase4_fragment_and_merge.md)
8. [Phase 4 - Development Guide](phase4_development.md)
9. [Post-Phase2 - Family Migration Backlog](family_migration_backlog.md)
10. [Predicate/Control Family - Registry-Owned Design](predicate_control_family_design.md)
11. [Predicate/Control Family - Development Guide](predicate_control_family_development.md)


## Scope Baseline

Current coupling hot spots are in:
- `include/gpusim/contracts.h` (`MicroOpOp` enum)
- `src/instruction/descriptor_registry.cpp` (string -> enum parse)
- `src/units/exec_core.cpp`/`src/units/mem_unit.cpp`/`src/units/control_unit.cpp` (switch dispatch)
- `src/simt/simt.cpp` (uop name mapping for observability)

The target outcome is that adding most new instructions should be:
- data-only for PTX/IR/uop mapping changes, or
- data + one isolated handler module (without global switch edits).
