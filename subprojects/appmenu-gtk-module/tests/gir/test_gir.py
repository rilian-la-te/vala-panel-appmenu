# SPDX-License-Identifier: LGPL-3.0-or-later
"""Checks that the AppmenuGtkParser typelib is usable from PyGObject.

The parsed GtkMenuShell is dumped with AppmenuGLibTranslator's print_string, the
same printer the C integration tests use, so the typelibs of both projects are
exercised together.
"""
import os
import gi

NS = "AppmenuGtkParser"
gi.require_version("Gtk", "3.0")
gi.require_version(NS, "@VERSION@")
gi.require_version("AppmenuGLibTranslator", "@TRANSLATOR_VERSION@")
from gi.repository import Gtk, Gio, AppmenuGLibTranslator as Tr, AppmenuGtkParser as P

os.environ.setdefault("NO_AT_BRIDGE", "1")
if not Gtk.init_check()[0]:
    raise SystemExit(77)  # Meson: skip - no display available

source = Gio.Menu()
section = Gio.Menu()
section.append("New", "app.new")
section.append("Save & Close", "app.save-close")
source.append_section(None, section)
submenu = Gio.Menu()
submenu.append("Recent 1", "app.recent1")
source.append_submenu("Open Recent", submenu)

menubar = Gtk.MenuBar()
Gtk.MenuShell.bind_model(menubar, source, None, True)

shell = P.MenuShell.new(menubar)
assert isinstance(shell, Gio.MenuModel), "MenuShell is not a GMenuModel"

# The parser only emits 'unity.*' actions once an action group is attached.
P.ActionGroup.connect_shell(P.ActionGroup.new(Gio.SimpleActionGroup.new()), shell)

dump = Tr.print_string(shell)
for want in ("New", "Save &amp; Close", "Open Recent", "Recent 1"):
    assert want in dump, "%r missing from the parsed model:\n%s" % (want, dump)
assert "unity." in dump, "parser emitted no 'unity.*' actions:\n%s" % dump
print("GIR bindings OK")
