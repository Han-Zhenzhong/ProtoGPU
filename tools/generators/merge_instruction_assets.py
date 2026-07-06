#!/usr/bin/env python3
"""Merge and validate fragment-based instruction assets for ProtoGPU.

This tool supports three actions:
- validate: validate fragments and semantic contracts only
- merge: validate + merge into canonical generated outputs
- report: validate + write machine-readable report only
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import Any, Dict, List, Sequence, Tuple

ALLOWED_OPERAND_KINDS = {"reg", "pred", "imm", "addr", "symbol", "special"}
ALLOWED_UOP_KINDS = {"EXEC", "MEM", "CTRL"}
# Phase 3 canonical known op-name set from uop_registry.cpp.
KNOWN_UOP_OPS = {
    "MOV",
    "CVT",
    "ADD",
    "MUL",
    "SHL",
    "SHFL",
    "FMA",
    "WARP_REDUCE_ADD",
    "SETP",
    "LD",
    "ST",
    "BRA",
    "RET",
}


@dataclass
class ValidationMessage:
    level: str
    code: str
    message: str


class ValidationError(Exception):
    pass


def canonical_str(v: Any) -> str:
    if not isinstance(v, str):
        raise ValidationError(f"expected string, got {type(v).__name__}")
    return v.strip()


def canonical_lower(v: Any) -> str:
    return canonical_str(v).lower()


def canonical_upper(v: Any) -> str:
    return canonical_str(v).upper()


def load_json(path: Path) -> Any:
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except Exception as exc:
        raise ValidationError(f"cannot parse JSON: {path}: {exc}") from exc


def discover_fragments(root: Path) -> List[Path]:
    if not root.exists():
        return []
    return sorted([p for p in root.rglob("*.json") if p.is_file()], key=lambda p: p.as_posix())


def _must_object(v: Any, where: str) -> Dict[str, Any]:
    if not isinstance(v, dict):
        raise ValidationError(f"{where}: expected object")
    return v


def _must_array(v: Any, where: str) -> List[Any]:
    if not isinstance(v, list):
        raise ValidationError(f"{where}: expected array")
    return v


def validate_ptx_fragment(path: Path, root: Any) -> List[Dict[str, Any]]:
    obj = _must_object(root, f"{path}")
    if "insts" not in obj:
        raise ValidationError(f"{path}: missing required key 'insts'")
    insts = _must_array(obj["insts"], f"{path}.insts")
    out: List[Dict[str, Any]] = []

    for idx, iv in enumerate(insts):
        where = f"{path}.insts[{idx}]"
        io = _must_object(iv, where)
        for req in ("ptx_opcode", "type_mod", "operand_kinds", "ir_op"):
            if req not in io:
                raise ValidationError(f"{where}: missing required key '{req}'")

        kinds = _must_array(io["operand_kinds"], f"{where}.operand_kinds")
        norm_kinds: List[str] = []
        for kidx, k in enumerate(kinds):
            kk = canonical_lower(k)
            if kk not in ALLOWED_OPERAND_KINDS:
                raise ValidationError(
                    f"{where}.operand_kinds[{kidx}]: invalid kind '{kk}', "
                    f"expected one of {sorted(ALLOWED_OPERAND_KINDS)}"
                )
            norm_kinds.append(kk)

        out.append(
            {
                "ptx_opcode": canonical_lower(io["ptx_opcode"]),
                "type_mod": canonical_lower(io["type_mod"]),
                "operand_kinds": norm_kinds,
                "ir_op": canonical_lower(io["ir_op"]),
            }
        )
    return out


def validate_desc_fragment(path: Path, root: Any) -> List[Dict[str, Any]]:
    obj = _must_object(root, f"{path}")
    if "insts" not in obj:
        raise ValidationError(f"{path}: missing required key 'insts'")
    insts = _must_array(obj["insts"], f"{path}.insts")
    out: List[Dict[str, Any]] = []

    for idx, iv in enumerate(insts):
        where = f"{path}.insts[{idx}]"
        io = _must_object(iv, where)
        for req in ("opcode", "type_mod", "operand_kinds", "uops"):
            if req not in io:
                raise ValidationError(f"{where}: missing required key '{req}'")

        kinds = _must_array(io["operand_kinds"], f"{where}.operand_kinds")
        norm_kinds: List[str] = []
        for kidx, k in enumerate(kinds):
            kk = canonical_lower(k)
            if kk not in ALLOWED_OPERAND_KINDS:
                raise ValidationError(
                    f"{where}.operand_kinds[{kidx}]: invalid kind '{kk}', "
                    f"expected one of {sorted(ALLOWED_OPERAND_KINDS)}"
                )
            norm_kinds.append(kk)

        uops = _must_array(io["uops"], f"{where}.uops")
        norm_uops: List[Dict[str, Any]] = []
        for uidx, uv in enumerate(uops):
            uwhere = f"{where}.uops[{uidx}]"
            uo = _must_object(uv, uwhere)
            for req in ("kind", "op", "in", "out"):
                if req not in uo:
                    raise ValidationError(f"{uwhere}: missing required key '{req}'")

            ukind = canonical_upper(uo["kind"])
            if ukind not in ALLOWED_UOP_KINDS:
                raise ValidationError(
                    f"{uwhere}.kind: invalid kind '{ukind}', expected one of {sorted(ALLOWED_UOP_KINDS)}"
                )

            uop = canonical_upper(uo["op"])
            if uop not in KNOWN_UOP_OPS:
                raise ValidationError(
                    f"{uwhere}.op: unresolved uop op '{uop}', expected one of {sorted(KNOWN_UOP_OPS)}"
                )

            in_idxs = _must_array(uo["in"], f"{uwhere}.in")
            out_idxs = _must_array(uo["out"], f"{uwhere}.out")

            def _norm_idx(v: Any, idx_where: str) -> int:
                if not isinstance(v, int):
                    raise ValidationError(f"{idx_where}: expected integer")
                return v

            norm_uops.append(
                {
                    "kind": ukind,
                    "op": uop,
                    "in": [_norm_idx(v, f"{uwhere}.in[{i}]") for i, v in enumerate(in_idxs)],
                    "out": [_norm_idx(v, f"{uwhere}.out[{i}]") for i, v in enumerate(out_idxs)],
                }
            )

        out.append(
            {
                "opcode": canonical_lower(io["opcode"]),
                "type_mod": canonical_lower(io["type_mod"]),
                "operand_kinds": norm_kinds,
                "uops": norm_uops,
            }
        )

    return out


def ptx_sort_key(e: Dict[str, Any]) -> Tuple[Any, ...]:
    type_mod = e["type_mod"]
    return (
        e["ptx_opcode"],
        ",".join(e["operand_kinds"]),
        1 if type_mod == "" else 0,
        type_mod,
        e["ir_op"],
    )


def desc_sort_key(e: Dict[str, Any]) -> Tuple[Any, ...]:
    type_mod = e["type_mod"]
    uops_key = json.dumps(e["uops"], sort_keys=True, separators=(",", ":"))
    return (
        e["opcode"],
        ",".join(e["operand_kinds"]),
        1 if type_mod == "" else 0,
        type_mod,
        uops_key,
    )


def semantic_validate(
    ptx_entries: Sequence[Dict[str, Any]],
    desc_entries: Sequence[Dict[str, Any]],
) -> List[ValidationMessage]:
    msgs: List[ValidationMessage] = []

    seen_ptx: Dict[Tuple[str, str, Tuple[str, ...]], str] = {}
    wildcard_count: Dict[Tuple[str, Tuple[str, ...]], int] = {}

    for e in ptx_entries:
        sig = (e["ptx_opcode"], e["type_mod"], tuple(e["operand_kinds"]))
        prev = seen_ptx.get(sig)
        if prev is not None:
            if prev != e["ir_op"]:
                msgs.append(
                    ValidationMessage(
                        "error",
                        "E_PTX_CONFLICT",
                        f"conflicting PTX signature {sig} maps to both '{prev}' and '{e['ir_op']}'",
                    )
                )
            else:
                msgs.append(
                    ValidationMessage(
                        "error",
                        "E_PTX_DUPLICATE",
                        f"duplicate PTX signature {sig} appears multiple times",
                    )
                )
        else:
            seen_ptx[sig] = e["ir_op"]

        if e["type_mod"] == "":
            k = (e["ptx_opcode"], tuple(e["operand_kinds"]))
            wildcard_count[k] = wildcard_count.get(k, 0) + 1

    for k, cnt in wildcard_count.items():
        if cnt > 1:
            msgs.append(
                ValidationMessage(
                    "error",
                    "E_PTX_AMBIGUOUS_WILDCARD",
                    f"ambiguous wildcard entries for opcode='{k[0]}', operand_kinds={list(k[1])} (count={cnt})",
                )
            )

    desc_index: Dict[Tuple[str, str, Tuple[str, ...]], bool] = {}
    desc_wildcards: Dict[Tuple[str, Tuple[str, ...]], bool] = {}
    desc_ops: Dict[str, bool] = {}
    for d in desc_entries:
        key = (d["opcode"], d["type_mod"], tuple(d["operand_kinds"]))
        desc_index[key] = True
        desc_ops[d["opcode"]] = True
        if d["type_mod"] == "":
            desc_wildcards[(d["opcode"], tuple(d["operand_kinds"]))] = True

    for e in ptx_entries:
        key_exact = (e["ir_op"], e["type_mod"], tuple(e["operand_kinds"]))
        key_wild = (e["ir_op"], tuple(e["operand_kinds"]))
        if (
            not desc_index.get(key_exact)
            and not desc_wildcards.get(key_wild)
            and not desc_ops.get(e["ir_op"])
        ):
            msgs.append(
                ValidationMessage(
                    "error",
                    "E_DANGLING_IR_OP",
                    "PTX mapping has no descriptor target for "
                    f"ir_op='{e['ir_op']}', type_mod='{e['type_mod']}', operand_kinds={e['operand_kinds']}",
                )
            )

    return msgs


def write_json(path: Path, payload: Dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(payload, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def write_report(path: Path, report: Dict[str, Any]) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(report, indent=2, sort_keys=True) + "\n", encoding="utf-8")


def build_report(
    ptx_fragment_files: Sequence[Path],
    desc_fragment_files: Sequence[Path],
    ptx_entries: Sequence[Dict[str, Any]],
    desc_entries: Sequence[Dict[str, Any]],
    msgs: Sequence[ValidationMessage],
) -> Dict[str, Any]:
    return {
        "summary": {
            "ptx_fragment_count": len(ptx_fragment_files),
            "desc_fragment_count": len(desc_fragment_files),
            "ptx_entry_count": len(ptx_entries),
            "desc_entry_count": len(desc_entries),
            "error_count": sum(1 for m in msgs if m.level == "error"),
            "warning_count": sum(1 for m in msgs if m.level == "warning"),
        },
        "fragments": {
            "ptx": [p.as_posix() for p in ptx_fragment_files],
            "desc": [p.as_posix() for p in desc_fragment_files],
        },
        "messages": [m.__dict__ for m in msgs],
    }


def parse_args(argv: Sequence[str]) -> argparse.Namespace:
    ap = argparse.ArgumentParser(description="Merge and validate fragment instruction assets")
    ap.add_argument("action", choices=["validate", "merge", "report"], help="tool action")
    ap.add_argument("--ptx-fragments-dir", required=True)
    ap.add_argument("--desc-fragments-dir", required=True)
    ap.add_argument("--ptx-schema", required=False, default="")
    ap.add_argument("--desc-schema", required=False, default="")
    ap.add_argument("--ptx-output", required=False, default="")
    ap.add_argument("--desc-output", required=False, default="")
    ap.add_argument("--report-output", required=False, default="")
    return ap.parse_args(argv)


def main(argv: Sequence[str]) -> int:
    ns = parse_args(argv)

    ptx_frag_root = Path(ns.ptx_fragments_dir)
    desc_frag_root = Path(ns.desc_fragments_dir)

    ptx_files = discover_fragments(ptx_frag_root)
    desc_files = discover_fragments(desc_frag_root)

    if not ptx_files:
        print(f"error: no PTX fragments found under {ptx_frag_root}", file=sys.stderr)
        return 2
    if not desc_files:
        print(f"error: no descriptor fragments found under {desc_frag_root}", file=sys.stderr)
        return 2

    ptx_entries: List[Dict[str, Any]] = []
    desc_entries: List[Dict[str, Any]] = []

    try:
        for p in ptx_files:
            ptx_entries.extend(validate_ptx_fragment(p, load_json(p)))
        for p in desc_files:
            desc_entries.extend(validate_desc_fragment(p, load_json(p)))
    except ValidationError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    ptx_entries.sort(key=ptx_sort_key)
    desc_entries.sort(key=desc_sort_key)

    msgs = semantic_validate(ptx_entries, desc_entries)
    report = build_report(ptx_files, desc_files, ptx_entries, desc_entries, msgs)

    errors = [m for m in msgs if m.level == "error"]
    for m in msgs:
        stream = sys.stderr if m.level == "error" else sys.stdout
        print(f"{m.level}: {m.code}: {m.message}", file=stream)

    if ns.action in {"merge", "report"}:
        if not ns.report_output:
            print("error: --report-output is required for action merge/report", file=sys.stderr)
            return 2
        write_report(Path(ns.report_output), report)

    if ns.action == "merge":
        if not ns.ptx_output or not ns.desc_output:
            print("error: --ptx-output and --desc-output are required for action merge", file=sys.stderr)
            return 2
        if errors:
            print("error: merge aborted due to validation errors", file=sys.stderr)
            return 1
        write_json(Path(ns.ptx_output), {"insts": ptx_entries})
        write_json(Path(ns.desc_output), {"insts": desc_entries})
        print(
            "merged: "
            f"ptx={ns.ptx_output} (entries={len(ptx_entries)}), "
            f"desc={ns.desc_output} (entries={len(desc_entries)})"
        )

    if ns.action == "validate":
        if errors:
            print("error: validation failed", file=sys.stderr)
            return 1
        print(
            "validation passed: "
            f"ptx_fragments={len(ptx_files)}, desc_fragments={len(desc_files)}, "
            f"ptx_entries={len(ptx_entries)}, desc_entries={len(desc_entries)}"
        )

    if ns.action == "report" and errors:
        return 1

    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
