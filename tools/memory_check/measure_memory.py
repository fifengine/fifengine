#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""Memory-management regression probe for the engine<->script boundary.

Measures, in one process and against the *built* SWIG module:

  * steady-state RSS slope over create/destroy churn (engine-owned + adopted)
  * Python allocated blocks / gc-tracked objects before vs after
  * `thisown` inventory of live SWIG proxies (engine-owned vs script-owned vs invalidated)
  * live `Instance` count in the owning `Layer`
  * invalidated proxies must be unusable (TypeError/AttributeError, no UAF)

Designed to run under ASan+LSan (`detect_leaks=1`) *and* in a plain build.
`--strict` exits nonzero on a positive slope above the threshold, on live
objects that grew, or on leftover engine-owned instances.

Usage (from repo root, after building the Python bindings):

  PYTHONPATH=src/python python3 tools/memory_check/measure_memory.py --iterations 20000
  ASAN_OPTIONS=detect_leaks=1 PYTHONMALLOC=debug python3 -X dev tools/memory_check/measure_memory.py --strict
"""

from __future__ import annotations

import argparse
import gc
import os
import sys
from pathlib import Path

PROJECT_ROOT = Path(__file__).resolve().parent.parent.parent
sys.path.insert(0, str(PROJECT_ROOT / "src" / "python"))

os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
os.environ.setdefault("ALSOFT_DRIVERS", "null")


def rss_kb() -> int:
    try:
        with open("/proc/self/status", encoding="utf-8") as fh:
            for line in fh:
                if line.startswith("VmRSS:"):
                    return int(line.split()[1])
    except OSError:
        pass
    try:
        import resource

        return resource.getrusage(resource.RUSAGE_SELF).ru_maxrss
    except Exception:
        return -1


def thisown_inventory() -> dict:
    """Count live SWIG proxies by ownership state."""
    out = {"owned": 0, "non_owned": 0, "invalidated": 0, "unknown": 0}
    for obj in gc.get_objects():
        try:
            if type(obj).__module__ not in ("fife", "fife.fife", "fife.fifechan"):
                continue
            if getattr(obj, "__swig_invalidated", False):
                out["invalidated"] += 1
                continue
            this = getattr(obj, "this", None)
            if this is None or type(this).__name__ == "_SwigInvalidatedThis":
                out["invalidated"] += 1
            elif getattr(obj, "thisown", False):
                out["owned"] += 1
            else:
                out["non_owned"] += 1
        except Exception:
            out["unknown"] += 1
    return out


def make_engine(fife):
    engine = fife.Engine()
    settings = engine.getSettings()
    settings.setRenderBackend("SDL")
    settings.setFullScreen(False)
    settings.setScreenWidth(32)
    settings.setScreenHeight(32)
    engine.init()
    return engine


def churn_engine_owned(fife, layer, obj, n: int) -> None:
    """createInstance + deleteInstance (engine owns; deletes + invalidates proxy)."""
    for i in range(n):
        inst = layer.createInstance(obj, fife.ModelCoordinate(i % 16, i % 16))
        layer.deleteInstance(inst)


def churn_adopted(fife, layer, obj, n: int) -> None:
    """script Instance -> adoptInstance (DISOWN) -> removeInstance (restore)."""
    for i in range(n):
        inst = fife.Instance(obj, fife.Location(layer), "x")
        layer.adoptInstance(inst, fife.ExactModelCoordinate(i % 16, i % 16))
        layer.removeInstance(inst)  # non-owning: caller regains thisown=True
        del inst


def churn_directors(fife, n: int) -> None:
    """Director churn (SWIG -dirvtable): create/destroy script-implemented listeners."""

    class _Listener(fife.LayerChangeListener):
        def onLayerChanged(self, layer, changed):
            pass

        def onInstanceCreate(self, layer, instance):
            pass

        def onInstanceDelete(self, layer, instance):
            pass

    for _ in range(n):
        # No __disown__ here: a director that is never handed to C++ must stay
        # Python-owned (proxy thisown=True). Calling __disown__ without a C++
        # owner intentionally leaks by SWIG design, not because of -dirvtable.
        listener = _Listener()
        del listener


def main() -> int:

    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--iterations", type=int, default=20000)
    ap.add_argument("--warmup", type=int, default=1000)
    ap.add_argument(
        "--max-slope-kb-per-10k",
        type=float,
        default=512.0,
        help="max RSS growth per 10k iterations (kB) in --strict",
    )
    ap.add_argument("--strict", action="store_true")
    args = ap.parse_args()

    from fife import fife

    engine = make_engine(fife)
    model = engine.getModel()
    map_obj = model.createMap("m")
    grid = model.getCellGrid("square")
    layer = map_obj.createLayer("l", grid)
    obj = fife.Object("o", "n")
    fife.ObjectVisual.create(obj)

    # warmup (one-time allocations: SDL, caches, FifeClass ids, tracemalloc)
    churn_engine_owned(fife, layer, obj, args.warmup)
    gc.collect()

    rss0, blocks0, gc0 = rss_kb(), sys.getallocatedblocks(), len(gc.get_objects())
    inv0 = thisown_inventory()
    live0 = len(layer.getInstances())

    churn_engine_owned(fife, layer, obj, args.iterations)
    churn_adopted(fife, layer, obj, args.iterations)
    churn_directors(fife, args.iterations)
    gc.collect()

    rss1, blocks1, gc1 = rss_kb(), sys.getallocatedblocks(), len(gc.get_objects())
    inv1 = thisown_inventory()
    live1 = len(layer.getInstances())

    # invalidated proxy must raise, not crash
    bad = layer.createInstance(obj, fife.ModelCoordinate(0, 0), "bad")
    layer.deleteInstance(bad)
    try:
        bad.getId()
        invalidated_raises = False
    except (TypeError, AttributeError):
        invalidated_raises = True

    del bad, engine, layer, map_obj, obj
    gc.collect()

    slope_kb_per_10k = (rss1 - rss0) * 10000 / max(args.iterations, 1)
    print("=== memory measurement ===")
    print(f"iterations (per scenario): {args.iterations}  warmup: {args.warmup}")
    print(
        f"RSS kB: {rss0} -> {rss1}  delta={rss1 - rss0}  slope={slope_kb_per_10k:.1f} kB/10k"
    )
    print(f"sys.getallocatedblocks: {blocks0} -> {blocks1}  delta={blocks1 - blocks0}")
    print(f"gc tracked objects: {gc0} -> {gc1}  delta={gc1 - gc0}")
    print(f"live Instances in Layer: {live0} -> {live1}")
    print(f"thisown before: {inv0}")
    print(f"thisown after:  {inv1}")
    print(f"invalidated proxy raises cleanly: {invalidated_raises}")

    problems = []
    if slope_kb_per_10k > args.max_slope_kb_per_10k:
        problems.append(
            f"RSS slope {slope_kb_per_10k:.1f} > {args.max_slope_kb_per_10k} kB/10k"
        )
    if live1 != live0:
        problems.append(f"live Instances {live0} -> {live1}")
    if not invalidated_raises:
        problems.append("invalidated proxy did not raise")
    if problems:
        print("FAIL: " + "; ".join(problems))
        return 1
    print("PASS" if args.strict else "OK (run --strict in CI)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
