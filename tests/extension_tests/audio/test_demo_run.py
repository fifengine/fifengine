# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""End-to-end smoke test of the audio playground."""

import os
import subprocess
import sys
from pathlib import Path

import pytest

DEMO_DIR = Path(__file__).resolve().parents[3] / "demos" / "audio"
# The demo's settings select the SDL x11 video driver.
HAS_DISPLAY = bool(os.environ.get("DISPLAY"))


@pytest.mark.skipif(not HAS_DISPLAY, reason="requires a display")
def test_demo_runs_and_quits():
    env = dict(
        os.environ,
        SDL_AUDIODRIVER="dummy",
        ALSOFT_DRIVERS="null",
    )
    result = subprocess.run(
        [sys.executable, "run.py", "--auto-quit", "1"],
        cwd=DEMO_DIR,
        env=env,
        capture_output=True,
        text=True,
        timeout=120,
        check=False,
    )
    assert result.returncode == 0, (result.stdout, result.stderr)
