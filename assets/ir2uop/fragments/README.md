# IR->uop Fragments

Authoring root for instruction descriptor fragments.

Layout convention:
- `assets/ir2uop/fragments/<family>/<instruction>.json`

Each fragment file must contain:
- top-level object with `insts` array
- each entry includes `opcode`, `type_mod`, `operand_kinds`, `uops`
