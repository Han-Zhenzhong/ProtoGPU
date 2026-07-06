# PTX->IR Fragments

Authoring root for PTX-to-IR mapping fragments.

Layout convention:
- `assets/ptx2ir/fragments/<family>/<instruction>.json`

Each fragment file must contain:
- top-level object with `insts` array
- each entry includes `ptx_opcode`, `type_mod`, `operand_kinds`, `ir_op`
