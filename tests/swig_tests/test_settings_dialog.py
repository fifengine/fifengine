# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

from fife.extensions.pychan.fife_pychansettings import FifePychanSettings


class _FakeEngineSettings:
    def getPossibleRenderBackends(self):
        return ["SDL", "OpenGL", "OpenGL_CORE", "DUMMY_NULL", "DUMMY_SURFACE"]


class _FakeEngine:
    def getSettings(self):
        return _FakeEngineSettings()


def _settings(tmp_path):
    settings_file = tmp_path / "settings.xml"
    settings_file.write_text("<Settings><Module name='FIFE'></Module></Settings>")
    return FifePychanSettings(app_name="test", settings_file=str(settings_file))


def test_render_backend_options_hide_dummy_backends(tmp_path):
    options = _settings(tmp_path)._supportedRenderBackends()
    assert "DUMMY_NULL" not in options
    assert "DUMMY_SURFACE" not in options
    assert "OpenGL_CORE" in options


def test_render_backend_options_follow_the_engine(tmp_path):
    settings = _settings(tmp_path)
    settings.engine = _FakeEngine()
    assert settings._supportedRenderBackends() == ["SDL", "OpenGL", "OpenGL_CORE"]
