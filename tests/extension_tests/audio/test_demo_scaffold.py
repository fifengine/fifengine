# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

import importlib.util
import sys
import xml.etree.ElementTree as ET
from pathlib import Path

DEMO_DIR = Path(__file__).resolve().parents[3] / "demos" / "audio"


def test_demo_xml_files_parse():
    ET.parse(DEMO_DIR / "gui" / "audio_demo.xml")
    ET.parse(DEMO_DIR / "config" / "fonts.xml")


def _load_demo_module():
    # run.py is launched from its own directory, so local imports resolve there.
    sys.path.insert(0, str(DEMO_DIR))
    try:
        spec = importlib.util.spec_from_file_location(
            "audio_demo_run", DEMO_DIR / "run.py"
        )
        assert spec is not None
        assert spec.loader is not None
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        return module
    finally:
        sys.path.remove(str(DEMO_DIR))


def test_demo_module_imports():
    module = _load_demo_module()
    assert hasattr(module, "AudioDemoApplication")


def test_audio_action_drops_widget_callback_arguments():
    module = _load_demo_module()

    class Fake:
        audio_ok = True
        _audio_shutdown = False

        @module.audio_action
        def handler(self, name):
            self.name = name

    fake = Fake()
    fake.handler("bell", widget=object(), event=object())
    assert fake.name == "bell"
