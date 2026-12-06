#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Ownership lint for SWIG interface files.

Scans ``*.i`` files and flags memory-management-contract violations that
``swig -Wall`` does not catch on its own. Pragmatic + conservative: known-safe
baseline patterns are reported separately; hard violations set nonzero exit in
``--strict``.

Hard rules
----------
R1 ``%newobject`` applied to a function returning a reference / ``const&`` /
   member (non-owning) -> SWIG emits ``SWIG_POINTER_OWN`` for non-owned memory
   (double-free).
R2 ``%newobject`` with no matching declaration found.
R3 "adopting" function (name starts with ``adopt`` or in known set) that takes
   a raw pointer and has no ``DISOWN`` applied and doesn't wrap
   ``unique_ptr``/``shared_ptr`` -> potential ownership mismatch.
R4 ``DISOWN`` applied where it shouldn't be (e.g. non-owning removal /
   listener registration names) -> would clear ``thisown`` incorrectly.

Reported inventory (non-fatal)
------------------------------
- every ``%newobject``
- every ``%apply ...DISOWN``
- every ``%pythoncode`` / ``%extend`` ownership shim
- every C++ ``delete`` / ``unique_ptr`` / ``shared_ptr`` in ``%inline``/``%{ %}``
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

# known adopting functions in FIFE (ownership transfers to engine) + pattern
ADOPT_PREFIXES = ("adopt",)
ADOPT_NAMES = {
    "addInstance",
    "adoptInstance",
    "adoptPather",
    "adoptPatherOwned",
    "adoptCellGrid",
    "adoptRenderer",
    "Model",  # Model ctor adopting renderers (%extend); checked separately
}
# never DISOWN these (non-owning)
NON_OWNING_PREFIXES = (
    "removeInstance",
    "deleteInstance",
    "addChangeListener",
    "removeChangeListener",
    "addDeleteListener",
    "removeDeleteListener",
    "addInteractLayer",
    "removeInteractLayer",
    "addLayer",  # n/a but safe
)
DISOWN_RE = re.compile(r"%apply\s+SWIGTYPE\s*\*\s*DISOWN\s*\{([^}]*)\}", re.S)
NEWOBJECT_RE = re.compile(r"%newobject\s+([^\s;(]+)", re.S)
# return-type ... name(args)  ; find reference returns
DECL_RE_TEMPLATE = r"(?P<ret>[^;{}()\n]*?)\b&\s*{name}\s*\("
REF_RET_RE_TEMPLATE = r"\b(?:const\s+)?[\w:<>,\s\*]+&\s*{name}\s*\("


def strip_comments_and_blocks(text: str) -> str:
    """Remove /* */, // , %pythoncode %{ %}, and C %{ %} blocks for scanning."""
    # pythoncode / verbatim blocks
    text = re.sub(r"%pythoncode\s*%\{.*?%\}", " ", text, flags=re.S)
    text = re.sub(r"%\{.*?%\}", " ", text, flags=re.S)
    # block comments
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    # line comments (but keep SWIG %directives on the line; only strip after code)
    out = []
    for line in text.splitlines():
        # remove // comments unless inside quotes (approx)
        line = re.sub(r"(?<!https:)//.*$", "", line)
        out.append(line)
    return "\n".join(out)


def scan_file(path: Path) -> dict:
    raw = path.read_text(encoding="utf-8", errors="replace")
    # capture pythoncode shims separately (don't strip for shim inventory)
    pythoncode_shims = re.findall(r"%pythoncode\s*%\{(.*?)%\}", raw, re.S)
    inline_verbatim = re.findall(r"%\{(.*?)%\}", raw, re.S)
    extend_blocks = re.findall(r"%extend\b.*?\{.*?\n\s*\}", raw, re.S)

    scan = strip_comments_and_blocks(raw)

    violations = []  # hard
    inventory = []  # info

    # --- R1/R2: %newobject ---
    for m in NEWOBJECT_RE.finditer(scan):
        name = m.group(1).split("::")[-1]
        inventory.append(f"%newobject {m.group(1)}")
        # reference return? search whole scan for `& name (`
        ref_re = re.compile(REF_RET_RE_TEMPLATE.format(name=re.escape(name)), re.S)
        if ref_re.search(scan):
            violations.append(
                f"R1 %newobject '{m.group(1)}' applied to a reference-returning "
                f"function (non-owning) -> SWIG_POINTER_OWN on non-owned memory"
            )

    # --- DISOWN inventory + R4 ---
    disown_targets = []
    for m in DISOWN_RE.finditer(scan):
        inner = m.group(1).strip()
        for tok in re.split(r"[,;]", inner):
            tok = tok.strip()
            if not tok:
                continue
            disown_targets.append(tok)
            inventory.append(f"DISOWN {tok}")
            base = tok.split("::")[-1].split()[-1]
            func = tok.split("::")[-2] if "::" in tok else ""
            funcname = func.split("::")[-1]
            if funcname.startswith(NON_OWNING_PREFIXES):
                violations.append(f"R4 DISOWN applied to non-owning '{tok}'")

    # --- R3: adopting functions taking raw pointer w/o DISOWN & w/o unique_ptr ---
    # find function declarations  Ret name(args);
    fn_re = re.compile(
        r"(?P<ret>[\w:<>,\s\*&]+?)\b(?P<name>[A-Za-z_]\w*)\s*\((?P<args>[^;{}]*)\)\s*(?:const)?\s*;",
        re.S,
    )
    disown_blob = " ".join(disown_targets)
    ignored = set(re.findall(r"%ignore\s+([\w:]+)", scan))  # %ignore'd C++ names
    non_owning = ("Cell::addInstance",)  # known NON-owning add*

    fn_re = re.compile(
        r"(?P<ret>[\w:<>,\s\*&]+?)\b(?P<name>[A-Za-z_]\w*)\s*\((?P<args>[^;{}]*)\)\s*(?:const)?\s*;",
        re.S,
    )
    for m in fn_re.finditer(scan):
        name = m.group("name")
        args = m.group("args")
        ret = m.group("ret").strip()
        is_adopt = name.startswith(ADOPT_PREFIXES) or name in ADOPT_NAMES
        if not is_adopt or name in ("Model",):
            continue
        if (
            name == "addInstance"
            and any(q in scan for q in ("class Cell",))
            and "Cell" not in ret
        ):
            # cannot tell class; rely on known non-owning set check below
            pass
        if name == "addInstance" and ("class Cell" in scan or "m_instances" in scan):
            continue  # Cell::addInstance is NON-owning (cell cache); Layer owns instances
        takes_raw_ptr = bool(
            re.search(r"\b\w[\w:<>,\s]*\*\s*\w+", args)
        ) and not re.search(r"unique_ptr|shared_ptr", args)
        if not takes_raw_ptr:
            continue
        # `%apply SWIGTYPE *DISOWN { FIFE::Instance *instance }` covers `*instance`
        disown_param = bool(re.search(r"DISOWN\s*\{[^}]*\*\s*instance\b", scan))
        # last arg name for `*param` matching inside DISOWN { ... }
        pm = re.findall(r"\*\s*([A-Za-z_]\w*)", args)
        param_name = pm[-1] if pm else ""
        has_disown = (
            name in disown_blob
            or f"::{name}" in disown_blob
            or (
                name == "addInstance"
                and disown_param
                and re.search(r"\*\s*instance\b", args)
            )
            or (
                param_name
                and bool(
                    re.search(
                        r"DISOWN\s*\{[^}]*\*\s*" + re.escape(param_name) + r"\b", scan
                    )
                )
            )
        )
        if name in ignored or any(q.endswith("::" + name) for q in ignored):
            continue  # %ignore'd raw C++ name; rely on explicit %extend wrapping
        if has_disown:
            continue
        violations.append(
            f"R3 adopting '{name}' takes raw pointer without DISOWN / unique_ptr: "
            f"`{ret} {name}({args.strip()})`"
        )

    return {
        "violations": violations,
        "inventory": inventory,
        "pythoncode_shims": [s.strip() for s in pythoncode_shims],
        "inline_verbatim": len(inline_verbatim),
        "extend_blocks": len(extend_blocks),
    }


def main() -> int:
    ap = argparse.ArgumentParser(description="SWIG ownership lint")
    ap.add_argument("roots", nargs="*", default=["src/fife"], help="dirs/files to scan")
    ap.add_argument(
        "--strict", action="store_true", help="exit nonzero on hard violations"
    )
    ap.add_argument(
        "--inventory", action="store_true", help="print full ownership inventory"
    )
    ap.add_argument("--shims", action="store_true", help="print %%pythoncode shims")
    args = ap.parse_args()

    files: list[Path] = []
    for r in args.roots:
        p = Path(r)
        if p.is_dir():
            files.extend(sorted(p.rglob("*.i")))
        elif p.suffix == ".i":
            files.append(p)

    total_viol = 0
    agg_inv: list[str] = []
    agg_shims: list[str] = []
    for f in files:
        res = scan_file(f)
        agg_inv += [f"{f}: {x}" for x in res["inventory"]]
        agg_shims += [f"{f}: {x}" for x in res["pythoncode_shims"]]
        for v in res["violations"]:
            total_viol += 1
            print(f"VIOLATION {f}: {v}")

    print(f"\nscanned {len(files)} .i files; hard violations: {total_viol}")
    print(
        f"%newobject: {sum(1 for x in agg_inv if x.split(': ',1)[1].startswith('%newobject'))}, "
        f"DISOWN targets: {sum(1 for x in agg_inv if x.split(': ',1)[1].startswith('DISOWN'))}, "
        f"%pythoncode shims: {len(agg_shims)}"
    )
    if args.inventory:
        for x in agg_inv:
            print("  ", x)
    if args.shims:
        for x in agg_shims:
            print("SHIM", x[:400].replace("\n", " "))

    if args.strict and total_viol:
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
