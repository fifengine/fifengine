# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors

"""
PychanSettings.

This module provides a GUI window for setting basic FIFE settings through
pychan.
"""

import os
from io import BytesIO, StringIO

from fife.extensions import pychan
from fife.extensions.fife_settings import Setting, SettingEntry

SETTINGS_GUI_XML = """\
<Window name="Settings" title="Settings">
	<Label text="Settings menu!" />
	<HBox>
		<VBox>
            <Label text="Display:" />
			<Label text="Resolution:" />
			<Label text="Renderer:" />
		</VBox>
		<VBox min_size="120,240">
            <DropDown name="display" min_size="120,0" />
			<DropDown name="screen_resolution" min_size="120,0" />
			<DropDown name="render_backend" min_size="120,0" />
		</VBox>
	</HBox>
	<CheckBox name="enable_fullscreen" text="Use the full screen mode" />
	<CheckBox name="enable_sound" text="Enable sound" />
	<HBox>
		<Spacer />
		<Button name="cancelButton" text="Cancel" />
		<Button name="okButton" text="Ok" />
		<Button name="defaultButton" text="Defaults" />
	</HBox>
</Window>
"""

CHANGES_REQUIRE_RESTART = """\
<Window title="Changes require restart">
	<Label text="Some of your changes require you to restart." />
	<HBox>
		<Spacer />
		<Button name="closeButton" text="Ok" />
	</HBox>
</Window>
"""

FIFE_MODULE = "FIFE"


class FifePychanSettings(Setting):
    """
    Settings dialog for FIFE using Pychan GUI.

    This class provides a GUI-based settings dialog for configuring
    FIFE engine settings.
    """

    def __init__(
        self,
        app_name="",
        settings_file="",
        default_settings_file="settings-dist.xml",
        settings_gui_xml="",
        changes_gui_xml="",
        copy_dist=True,
        serializer=None,
    ):

        super().__init__(
            app_name, settings_file, default_settings_file, copy_dist, serializer
        )

        self._optionsDialog = None
        self._gui_style = "default"
        self.changesRequireRestart = False

        if settings_gui_xml == "":
            self._settings_gui_xml = SETTINGS_GUI_XML
        else:
            self._settings_gui_xml = settings_gui_xml

        if changes_gui_xml == "":
            self._changes_gui_xml = CHANGES_REQUIRE_RESTART
        else:
            self._changes_gui_xml = changes_gui_xml

    def createAndAddEntry(
        self,
        module,
        name,
        widgetname,
        applyfunction=None,
        initialdata=None,
        requiresrestart=False,
    ):
        """Create and add a new setting entry.

        Parameters
        ----------
        module : str
            The Setting module this entry belongs to.
        name : str
            The setting's name.
        widgetname : str
            The name of the widget that is used to change this setting.
        applyfunction : callable, optional
            Function that makes the changes when the setting is saved.
        initialdata : str or bool or list or dict, optional
            Initial data for the widget; if the widget supports
            ``setInitialData()``, this will be used.
        requiresrestart : bool, optional
            Whether changing this setting requires a restart.
        """
        entry = PychanSettingEntry(
            module, name, widgetname, applyfunction, initialdata, requiresrestart
        )
        self.addEntry(entry)

    def _initDefaultSettingEntries(self):
        """
        Initialize the default fife setting entries.

        Not to be called from outside this class.
        """
        self.createAndAddEntry(
            FIFE_MODULE, "PlaySounds", "enable_sound", requiresrestart=True
        )
        self.createAndAddEntry(
            FIFE_MODULE, "FullScreen", "enable_fullscreen", requiresrestart=True
        )
        self.createAndAddEntry(
            FIFE_MODULE,
            "ScreenResolution",
            "screen_resolution",
            initialdata=self._resolutions,
            requiresrestart=True,
        )
        self.createAndAddEntry(
            FIFE_MODULE,
            "RenderBackend",
            "render_backend",
            initialdata=self._renderbackends,
            requiresrestart=True,
        )
        self.createAndAddEntry(
            FIFE_MODULE,
            "Display",
            "display",
            initialdata=self._displayDropdownLabels(),
            requiresrestart=True,
        )

    def _displayDropdownLabels(self):
        return [f"Display {index + 1}" for index in self._displays]

    # sets valid resolution options in the settings->Resolution
    def setValidResolutions(self, options):
        """
        Set valid resolution options in the settings.

        Parameters
        ----------
        options : list
            List of valid screen resolutions.
        """
        if options:
            self._resolutions = options
        self.createAndAddEntry(
            FIFE_MODULE,
            "ScreenResolution",
            "screen_resolution",
            initialdata=self._resolutions,
            requiresrestart=True,
        )

    # sets valid display options in the settings->Display
    def setValidDisplays(self, options):
        """
        Set valid display options in the settings.

        Parameters
        ----------
        options : list
            List of valid display indices.
        """
        if options:
            normalized = sorted({int(display) for display in options})
            if len(normalized) <= 1:
                normalized = [0, 1]
            self._displays = normalized
        elif len(self._displays) <= 1:
            self._displays = [0, 1]
        self.createAndAddEntry(
            FIFE_MODULE,
            "Display",
            "display",
            initialdata=self._displayDropdownLabels(),
            requiresrestart=True,
        )

    def setGuiStyle(self, style):
        """
        Set a custom GUI style used for the options dialog.

        Parameters
        ----------
        style : str
            Pychan style to be used.
        """
        self._gui_style = style

    def showSettingsDialog(self):
        """Show the default settings dialog."""
        self.changesRequireRestart = False
        self.isSetToDefault = False
        if not self._optionsDialog:
            self._loadSettingsDialog()

        self._refreshRenderBackendOptions()
        self.fillWidgets()
        self._optionsDialog.show()

    def _refreshRenderBackendOptions(self):
        """Limit the renderer dropdown to backends this build supports."""
        module_entries = self._entries.get(FIFE_MODULE)
        if not module_entries:
            return
        entry = module_entries.get("RenderBackend")
        if entry is not None:
            options = self._supportedRenderBackends()
            if self.engine is not None:
                current = self.engine.getRenderBackend().getName()
                if current not in options:
                    # Keep a dev/CI-only backend selectable if it is running.
                    options.append(current)
            entry.initialdata = options

    def _loadSettingsDialog(self):
        """Load the XML with the default settings dialog.

        Returns
        -------
        object
            The loaded options dialog widget (pychan widget) or None on failure.
        """
        self._optionsDialog = self._loadWidget(self._settings_gui_xml)
        self._optionsDialog.stylize(self._gui_style)
        self._optionsDialog.mapEvents(
            {
                "okButton": self._applySettings,
                "cancelButton": self._optionsDialog.hide,
                "defaultButton": self.setDefaults,
            }
        )
        return self._optionsDialog

    def _loadWidget(self, widget):
        """Load a widget from XML.

        Parameters
        ----------
        widget : str or io.BytesIO or io.StringIO
            XML content or file-like object containing the widget description.

        Returns
        -------
        object
            The loaded pychan widget instance.
        """
        if os.path.isfile(self._settings_gui_xml):
            return pychan.loadXML(widget)
        else:
            try:
                return pychan.loadXML(BytesIO(widget))
            except TypeError:
                return pychan.loadXML(StringIO(widget))

    def fillWidgets(self):
        """Fill the settings dialog widgets with current values.

        Raises
        ------
        ValueError
            If a widget's initialdata does not contain the current value.
        """
        for module in self._entries.values():
            for entry in module.values():
                widget = self._optionsDialog.findChildByName(entry.settingwidgetname)

                """
				little change to prevent crash from no settings
				in settings.xml file
				"""
                """
				The checking of value for None is specially for the clients who use settings
				with different names under modules other than "FIFE" for which we have no
				default value to set. This will prevent the settings widget from crash
				"""
                value = self.get(entry.module, entry.name)

                if entry.name == "RenderBackend" and self.engine is not None:
                    # Show the backend the engine is actually running. An
                    # unsupported saved value already fell back at startup and
                    # is not in the filtered dropdown.
                    value = self.engine.getRenderBackend().getName()

                if entry.name == "Display" and isinstance(entry.initialdata, list):
                    try:
                        display_index = self._displays.index(int(value))
                        entry.initializeWidget(widget, display_index)
                        continue
                    except (TypeError, ValueError):
                        pass

                if isinstance(entry.initialdata, list):
                    try:
                        value = entry.initialdata.index(value)
                    except ValueError:
                        raise ValueError(
                            '"'
                            + str(value)
                            + '" is not a valid value for '
                            + entry.name
                            + ". Valid options: "
                            + str(entry.initialdata)
                        ) from None
                elif isinstance(entry.initialdata, dict):
                    try:
                        value = list(entry.initialdata.values()).index(value)
                    except ValueError:
                        raise ValueError(
                            '"'
                            + str(value)
                            + '" is not a valid value for '
                            + entry.name
                            + ". Valid options: "
                            + str(list(entry.initialdata.values()))
                        ) from None
                entry.initializeWidget(widget, value)

    def _applySettings(self):
        """
        Write the settings file.

        If a change requires a restart of the engine, notify the user with
        a small dialog box.
        """
        for module in self._entries.values():
            for entry in module.values():
                widget = self._optionsDialog.findChildByName(entry.settingwidgetname)
                data = widget.getData()

                # If the data is a list we need to get the correct selected data
                # from the list. This is needed for e.g. dropdowns or listboxs
                if type(entry.initialdata) is list:
                    data = entry.initialdata[data]
                elif isinstance(entry.initialdata, dict):
                    data = list(entry.initialdata.values())[data]

                if entry.name == "Display":
                    selected_index = widget.getData()
                    if 0 <= selected_index < len(self._displays):
                        data = self._displays[selected_index]
                    else:
                        data = self._displays[0]

                # only take action if something really changed
                if data != self.get(entry.module, entry.name):
                    self.set(entry.module, entry.name, data)
                    entry.onApply(data)

                    if entry.requiresrestart:
                        self.changesRequireRestart = True

        super().saveSettings()

        self._optionsDialog.hide()
        if self.changesRequireRestart:
            self._showChangeRequireRestartDialog()

    def _showChangeRequireRestartDialog(self):
        """
        Show a dialog informing the user that a restart is required.

        This dialog is shown when changes require the engine to be restarted.
        """
        RestartDlg = self._loadWidget(self._changes_gui_xml)
        RestartDlg.stylize(self._gui_style)
        RestartDlg.mapEvents({"closeButton": RestartDlg.hide})
        RestartDlg.show()

    def setDefaults(self):
        """Reset all settings to their default values."""
        super().setDefaults()

        # On startup the settings dialog is not yet initialized.  We dont
        # fill the widgets with data in that case.
        if self._optionsDialog:
            self.fillWidgets()


class PychanSettingEntry(SettingEntry):
    """
    A setting entry for Pychan-based settings.

    Parameters
    ----------
    module : str
        The module this setting belongs to.
    name : str
        The name of the setting.
    widgetname : str
        The name of the widget used to change this setting.
    applyfunction : callable, optional
        Function to call when applying the setting.
    initialdata : object, optional
        Initial data for the widget.
    requiresrestart : bool, optional
        Whether changing this setting requires a restart.
    """

    def __init__(
        self,
        module,
        name,
        widgetname,
        applyfunction=None,
        initialdata=None,
        requiresrestart=False,
    ):
        super().__init__(module, name, applyfunction, initialdata, requiresrestart)

        self._settingwidgetname = widgetname

    def initializeWidget(self, widget, currentValue):
        """Initialize the widget with needed data."""
        if self._initialdata is not None:
            widget.setInitialData(self._initialdata)
        widget.setData(currentValue)

    def _getSettingWidgetName(self):
        return self._settingwidgetname

    def _setSettingWidgetName(self, settingwidgetname):
        self._settingwidgetname = settingwidgetname

    settingwidgetname = property(_getSettingWidgetName, _setSettingWidgetName)

    def __str__(self):
        """
        Return a string representation of the setting entry.

        Returns
        -------
        str
            String representation of the entry.
        """
        return (
            "SettingEntry: "
            + self.name
            + " Module: "
            + self.module
            + " Widget: "
            + self.settingwidgetname
            + " requiresrestart: "
            + str(self.requiresrestart)
            + " initialdata: "
            + str(self.initialdata)
        )
