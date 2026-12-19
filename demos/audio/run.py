#!/usr/bin/env python

# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""FIFE audio playground."""

from fife.extensions import pychan
from fife.extensions.pychan import pychanbasicapplication


class AudioDemoApplication(pychanbasicapplication.PychanApplicationBase):
    """Playground window for the FIFE audio layer."""

    def __init__(self):
        super().__init__()
        pychan.manager.hook.guimanager.setDefaultFont("FreeSans", 12)
        self.gui = pychan.loadXML("gui/audio_demo.xml")
        self.gui.mapEvents({"quitButton": self.quit})
        self.gui.show()


if __name__ == "__main__":
    AudioDemoApplication().run()
