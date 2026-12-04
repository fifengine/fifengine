# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 FIFE contributors

"""Stress/benchmark for event-driven, spatially indexed DISTANCE triggers.

Measures the cost of idle trigger updates and of subject movements with many
distant targets, cross-layer targets, and many independent subjects. The
exposed getDistanceEvaluationCount() verifies that the spatial discovery
actually skips watches instead of merely making their narrow phase cheaper.

Run from the repository root:

    .venv/bin/python tools/benchmark/benchmark_distance_triggers.py
"""

import ctypes
import os
import sys
import time
from pathlib import Path


def _prepend_env_path(var_name, path):
    path_str = str(path)
    parts = [p for p in os.environ.get(var_name, "").split(os.pathsep) if p]
    if path_str in parts:
        return
    os.environ[var_name] = (
        path_str if not parts else path_str + os.pathsep + os.environ[var_name]
    )


def _bootstrap_runtime_paths(repo_root):
    local_build = repo_root / "out" / "build" / "clang22-x64-linux-dbg-cov"
    if local_build.is_dir():
        if str(local_build) not in sys.path:
            sys.path.insert(0, str(local_build))
        _prepend_env_path("PYTHONPATH", local_build)
        _prepend_env_path("LD_LIBRARY_PATH", local_build)

    dependency_lib = (
        repo_root / "out" / "fife-dependencies" / "x64-linux" / "install" / "lib"
    )
    if dependency_lib.is_dir():
        _prepend_env_path("LD_LIBRARY_PATH", dependency_lib)

    # A scikit-build editable install can shadow freshly built bindings with a
    # stale _fife_swig.so; prefer the local build directory instead.
    sys.meta_path = [
        finder
        for finder in sys.meta_path
        if type(finder).__name__ != "ScikitBuildRedirectingFinder"
    ]


def _set_headless_defaults():
    os.environ.setdefault("SDL_VIDEODRIVER", "dummy")
    os.environ.setdefault("SDL_AUDIODRIVER", "dummy")
    os.environ.setdefault("ALSOFT_DRIVERS", "null")


def _preload_native_libs(repo_root):
    candidates = [
        repo_root
        / "out"
        / "fife-dependencies"
        / "x64-linux"
        / "install"
        / "lib"
        / "libfifechan.so",
        repo_root / "out" / "build" / "clang22-x64-linux-dbg-cov" / "libfifengine.so",
    ]
    for lib in candidates:
        if lib.is_file():
            ctypes.CDLL(str(lib), mode=ctypes.RTLD_GLOBAL)


def _measure(label, fn):
    start = time.perf_counter()
    fn()
    return label, time.perf_counter() - start


def _build_engine(fife, repo_root):
    engine = fife.Engine()
    settings = engine.getSettings()
    settings.setRenderBackend("SDL")
    settings.setScreenWidth(1)
    settings.setScreenHeight(1)
    settings.setDefaultFontPath(str(repo_root / "tests" / "data" / "FreeMono.ttf"))
    settings.setWindowTitle("FIFE distance trigger benchmark")
    engine.init()
    return engine


def _add_instance(fife, model, layer, name, x):
    obj = model.createObject("bench_obj_" + name, "bench_namespace")
    return layer.createInstance(obj, fife.ExactModelCoordinate(x, 0, 0), name)


def _add_distance_trigger(manager, name, subject, target):
    trigger = manager.createTrigger(name)
    trigger.addDistanceCondition(subject, target, 2.0)
    return trigger


def main():
    """Run all distance-trigger stress scenarios and print their timings."""
    repo_root = Path(__file__).resolve().parents[2]
    _bootstrap_runtime_paths(repo_root)
    _set_headless_defaults()
    _preload_native_libs(repo_root)

    from fife import fife  # noqa: PLC0415

    engine = _build_engine(fife, repo_root)
    try:
        model = engine.getModel()
        far_targets = 200
        cross_targets = 20
        many_subjects = 100
        moves = 100

        # Scenario 1: one subject, 200 far same-layer targets + 20 cross-layer targets.
        first_map = model.createMap("distance_bench_far")
        grid = model.getCellGrid("square")
        layer = first_map.createLayer("main", grid)
        other_layer = first_map.createLayer("other", grid)
        layer.setWalkable(True)
        other_layer.setWalkable(True)
        first_map.initializeCellCaches()
        manager = first_map.getTriggerManager()

        subject = _add_instance(fife, model, layer, "subject", 0.0)
        for i in range(far_targets):
            target = _add_instance(fife, model, layer, f"far_{i}", 50.0 + i)
            _add_distance_trigger(manager, f"far_trigger_{i}", subject, target)
        for i in range(cross_targets):
            target = _add_instance(fife, model, other_layer, f"cross_{i}", 80.0 + i)
            _add_distance_trigger(manager, f"cross_trigger_{i}", subject, target)

        engine.pump()
        baseline = manager.getDistanceEvaluationCount()
        assert baseline == far_targets + cross_targets, baseline

        def bench_idle():
            for _ in range(moves):
                engine.pump()

        label, elapsed = _measure("idle_updates_100", bench_idle)
        idle_delta = manager.getDistanceEvaluationCount() - baseline
        assert idle_delta == 0, idle_delta
        print(f"- {label}: {elapsed:.6f}s (distance evaluations: {idle_delta})")

        def bench_one_subject_many_targets():
            for i in range(moves):
                location = fife.Location(layer)
                x = 0.5 if i % 2 == 0 else 0.0
                location.setExactLayerCoordinates(fife.ExactModelCoordinate(x, 0, 0))
                subject.setLocation(location)
                engine.pump()

        label, elapsed = _measure(
            "subject_moves_100_targets_220", bench_one_subject_many_targets
        )
        move_delta = manager.getDistanceEvaluationCount() - baseline
        # Same-layer targets at x>=50 are outside the padded query and skipped.
        # Cross-layer watches use the conservative fallback (20 per move).
        expected = moves * cross_targets
        assert move_delta == expected, (move_delta, expected)
        print(f"- {label}: {elapsed:.6f}s (distance evaluations: {move_delta})")

        # Scenario 2: many independent subjects; moving one must dirty only its watch.
        second_map = model.createMap("distance_bench_many_subjects")
        bench_layer = second_map.createLayer("bench", grid)
        bench_layer.setWalkable(True)
        second_map.initializeCellCaches()
        second_manager = second_map.getTriggerManager()
        subjects = []
        for i in range(many_subjects):
            mover = _add_instance(fife, model, bench_layer, f"mover_{i}", float(i))
            target = _add_instance(
                fife, model, bench_layer, f"target_{i}", 10.0 * i + 3.0
            )
            _add_distance_trigger(second_manager, f"trigger_{i}", mover, target)
            subjects.append(mover)

        engine.pump()
        second_baseline = second_manager.getDistanceEvaluationCount()
        assert second_baseline == many_subjects, second_baseline

        def bench_many_subjects():
            for i in range(moves):
                location = fife.Location(bench_layer)
                x = 0.5 if i % 2 == 0 else 0.0
                location.setExactLayerCoordinates(fife.ExactModelCoordinate(x, 0, 0))
                subjects[0].setLocation(location)
                engine.pump()

        label, elapsed = _measure("many_subjects_100_moves_100", bench_many_subjects)
        many_delta = second_manager.getDistanceEvaluationCount() - second_baseline
        assert many_delta == moves, (many_delta, moves)
        print(f"- {label}: {elapsed:.6f}s (distance evaluations: {many_delta})")

        print("distance trigger benchmark checks passed")
    finally:
        engine.destroy()


if __name__ == "__main__":
    main()
