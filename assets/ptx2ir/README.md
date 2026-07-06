# assets/ptx2ir/

PTX-to-IR mapping assets.

## Authoring Model (Phase 4)

- Author in fragments under `assets/ptx2ir/fragments/<family>/<instruction>.json`.
- Build-time merge generates canonical output:
  - `assets/ptx2ir/ptx64_ir_maps.generated.json`

## Runtime Consumption

Default runtime/test paths should use generated outputs.
Legacy monolith files are retained for compatibility during migration.

## Constraints

- Fragment JSON must contain an `insts` array.
- Each entry must include: `ptx_opcode`, `type_mod`, `operand_kinds`, `ir_op`.
- `operand_kinds` values must be one of: `reg`, `pred`, `imm`, `addr`, `symbol`, `special`.
