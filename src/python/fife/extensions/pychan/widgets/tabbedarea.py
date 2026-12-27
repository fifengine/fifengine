# SPDX-License-Identifier: LGPL-2.1-or-later
# SPDX-FileCopyrightText: 2005 - 2026 Fifengine contributors
"""Widget module for PyChan - contains the Tabbedarea class."""

from fife import fifechan
from fife.extensions.pychan.attrs import IntAttr, UnicodeAttr

from .common import get_manager
from .containers import Container


class Tab(Container):
    """A tab widget.

    It can be used as a container.
    """

    ATTRIBUTES = Container.ATTRIBUTES + [
        UnicodeAttr("content_name"),
    ]
    DEFAULT_HEXPAND = True
    DEFAULT_VEXPAND = False
    DEFAULT_MARGINS = 0, 0
    DEFAULT_PADDING = 0

    def __init__(
        self,
        parent=None,
        name=None,
        size=None,
        min_size=None,
        max_size=None,
        fixed_size=None,
        margins=None,
        padding=None,
        helptext=None,
        position=None,
        style=None,
        hexpand=None,
        vexpand=None,
        font=None,
        base_color=None,
        background_color=None,
        foreground_color=None,
        selection_color=None,
        border_color=None,
        outline_color=None,
        border_size=None,
        outline_size=None,
        position_technique=None,
        is_focusable=None,
        comment=None,
        background_image=None,
        opaque=None,
        _real_widget=None,
    ):

        if _real_widget is None:
            _real_widget = fifechan.Tab()
        # name of the widget that is associated with this tab
        self.content_name = None

        super().__init__(
            parent=parent,
            name=name,
            size=size,
            min_size=min_size,
            max_size=max_size,
            fixed_size=fixed_size,
            margins=margins,
            padding=padding,
            helptext=helptext,
            position=position,
            style=style,
            hexpand=hexpand,
            vexpand=vexpand,
            font=font,
            base_color=base_color,
            background_color=background_color,
            foreground_color=foreground_color,
            selection_color=selection_color,
            border_color=border_color,
            outline_color=outline_color,
            border_size=border_size,
            outline_size=outline_size,
            position_technique=position_technique,
            is_focusable=is_focusable,
            comment=comment,
            background_image=background_image,
            opaque=opaque,
            _real_widget=_real_widget,
        )

    def addTabToWidget(self, widget):
        """Add a widget to this tab."""
        if widget.tab is self:
            return
        if widget.tab is not None:
            self.removeTabFromWidget(widget)
        widget.tab = self

    def removeTabFromWidget(self, widget):
        """Remove a widget from this tab."""
        if widget.tab == self:
            widget.tab = None

    def clone(self, prefix):
        """Create a clone of this Tab with a name prefix.

        Returns
        -------
        Tab
            New Tab instance cloned from this one.
        """
        tabClone = Tab(
            None,
            self._createNameWithPrefix(prefix),
            self.size,
            self.min_size,
            self.max_size,
            self.fixed_size,
            self.margins,
            self.padding,
            self.helptext,
            self.position,
            self.style,
            self.hexpand,
            self.vexpand,
            self.font,
            self.base_color,
            self.background_color,
            self.foreground_color,
            self.selection_color,
            self.border_color,
            self.outline_color,
            self.border_size,
            self.outline_size,
            self.position_technique,
            self.is_focusable,
            self.comment,
            self.background_image,
            self.opaque,
        )

        tabClone.addChildren(self._cloneChildren(prefix))

        return tabClone


class TabbedArea(Container):
    """Tabbed area class for organizing widgets into tabs.

    Attributes
    ----------
    select_tab_index: int
        Index of the selected tab.
    select_tab: str
        Name of the tab to select.
    """

    ATTRIBUTES = Container.ATTRIBUTES + [
        IntAttr("select_tab_index"),
        UnicodeAttr("select_tab"),
    ]

    DEFAULT_OPAQUE = False
    DEFAULT_MARGINS = 0, 0
    DEFAULT_PADDING = 0
    DEFAULT_LAYOUT = "Horizontal"
    DEFAULT_POSITION_TECHNIQUE = "automatic"

    def __init__(
        self,
        parent=None,
        name=None,
        size=None,
        min_size=None,
        max_size=None,
        fixed_size=None,
        margins=None,
        padding=None,
        helptext=None,
        position=None,
        style=None,
        hexpand=None,
        vexpand=None,
        font=None,
        base_color=None,
        background_color=None,
        foreground_color=None,
        selection_color=None,
        border_color=None,
        outline_color=None,
        border_size=None,
        outline_size=None,
        position_technique=None,
        is_focusable=None,
        comment=None,
        background_image=None,
        opaque=None,
        _real_widget=None,
        select_tab_index=None,
        select_tab=None,
    ):

        if _real_widget is None:
            _real_widget = fifechan.TabbedArea()

        super().__init__(
            parent=parent,
            name=name,
            size=size,
            min_size=min_size,
            max_size=max_size,
            fixed_size=fixed_size,
            margins=margins,
            padding=padding,
            helptext=helptext,
            position=position,
            style=style,
            hexpand=hexpand,
            vexpand=vexpand,
            font=font,
            base_color=base_color,
            background_color=background_color,
            foreground_color=foreground_color,
            selection_color=selection_color,
            border_color=border_color,
            outline_color=outline_color,
            border_size=border_size,
            outline_size=outline_size,
            position_technique=position_technique,
            is_focusable=is_focusable,
            comment=comment,
            background_image=background_image,
            opaque=opaque,
            _real_widget=_real_widget,
        )

        self.tab_definitions = {}
        # only use one
        if select_tab_index is not None:
            self.select_tab_index = select_tab_index
        elif select_tab is not None:
            self.select_tab = select_tab

    def clone(self, prefix):
        """Create a clone of this TabbedArea with a name prefix.

        Returns
        -------
        TabbedArea
            New TabbedArea instance.
        """
        tabbedareaClone = TabbedArea(
            None,
            self._createNameWithPrefix(prefix),
            self.size,
            self.min_size,
            self.max_size,
            self.fixed_size,
            self.margins,
            self.padding,
            self.helptext,
            self.position,
            self.style,
            self.hexpand,
            self.vexpand,
            self.font,
            self.base_color,
            self.background_color,
            self.foreground_color,
            self.selection_color,
            self.border_color,
            self.outline_color,
            self.border_size,
            self.outline_size,
            self.position_technique,
            self.is_focusable,
            self.comment,
            self.background_image,
            self.opaque,
            self.select_tab_index,
        )

        tabbedareaClone.addChildren(self._cloneChildren(prefix))

        return tabbedareaClone

    def _destroy_children(self):
        """Return direct child widgets and tabs to destroy.

        Returns
        -------
        list
            Child widgets and associated tab widgets.
        """
        children = list(self.children)
        seen = set()
        for child in list(children):
            tab = getattr(child, "tab", None)
            if tab is not None and id(tab) not in seen:
                seen.add(id(tab))
                children.append(tab)
        for tab in getattr(self, "tab_definitions", {}).values():
            if tab is not None and id(tab) not in seen:
                seen.add(id(tab))
                children.append(tab)
        return children

    def addChild(self, widget):
        """Add a child widget to the container."""
        # if the widget have no tabwidget, we try to find one
        if widget.tab is None:
            tab = self.getTabDefinition(widget)
            tab.addTabToWidget(widget)

        widget.parent = self

        if widget.max_size[0] > self.max_size[0] or widget.max_size[1] > self.max_size[1]:
            widget.max_size = self.max_size

        self.children.append(widget)

        # add real tab and real widget
        self.real_widget.addTab(widget.tab.real_widget, widget.real_widget)

        # add all to the manager
        def _add(added_widget):
            if not added_widget._added:
                get_manager().addWidget(added_widget)
            if added_widget._top_added:
                get_manager().removeTopWidget(added_widget)

        widget.deepApply(_add)

    def removeChild(self, widget):
        """Remove a child widget from the container.

        Raises
        ------
        RuntimeError
            If `widget` is not a direct child of this TabbedArea.
        """
        if widget not in self.children:
            raise RuntimeError(
                f"{str(self)} does not have {str(widget)} as direct tab widget."
            )

        # remove all from the manager
        def _remove(removed_widget):
            if removed_widget._added:
                get_manager().removeWidget(removed_widget)
            if removed_widget._top_added:
                get_manager().removeTopWidget(removed_widget)

        widget.deepApply(_remove)

        i = self.children.index(widget)
        self.real_widget.removeTabWithIndex(i)
        self.children.remove(widget)
        widget.parent = None

    def addTabDefinition(self, widget):
        """Register a Tab definition used during XML loading."""
        # The tab have the content_name that should be equal to
        # the name of the contained widget
        self.tab_definitions[widget.content_name] = widget

    def getTabDefinition(self, widget):
        """Retrieve the Tab definition associated with a widget.

        Returns
        -------
        Tab
            The Tab definition associated with the given widget.

        Raises
        ------
        RuntimeError
            If no matching definition exists.
        """
        name = widget.name
        if name in self.tab_definitions:
            widget = self.tab_definitions[name]
            del self.tab_definitions[name]
            return widget
        else:
            raise RuntimeError(
                f"{str(self)} does not have {str(name)} in the tab definitions."
            )

    def getNumberOfTabs(self):
        """Return the number of tabs in this TabbedArea.

        Returns
        -------
        int
            Number of tabs.
        """
        return self.real_widget.getNumberOfTabs()

    def isTabSelected(self, widget):
        """Return whether the provided widget's tab is selected.

        Returns
        -------
        bool
            True if the widget's tab is selected, False otherwise.
        """
        i = self.children.index(widget)
        return self.real_widget.isTabSelected(i)

    def _setSelectedTab(self, widget):
        if isinstance(widget, str):
            widget = self.findChild(name=widget)
        if widget is not None:
            i = self.children.index(widget)
            self.real_widget.setSelectedTab(i)

    def _getSelectedTab(self):
        i = self.real_widget.getSelectedTabIndex()
        return self.children[i]

    select_tab = property(_getSelectedTab, _setSelectedTab)

    def _setSelectedTabIndex(self, index):
        self.real_widget.setSelectedTab(index)

    def _getSelectedTabIndex(self):
        return self.real_widget.getSelectedTabIndex()

    select_tab_index = property(_getSelectedTabIndex, _setSelectedTabIndex)
