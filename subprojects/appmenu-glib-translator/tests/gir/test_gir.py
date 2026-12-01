# SPDX-License-Identifier: LGPL-3.0-or-later
"""Checks that the AppmenuGLibTranslator typelib is usable from PyGObject."""
import gc
import gi

NS = "AppmenuGLibTranslator"
gi.require_version(NS, "@VERSION@")
from gi.repository import AppmenuGLibTranslator as T, Gio, GLib

BUS = "org.appmenu_glib_translator.gir.Exporter"
PATH = "/exporter"


def pump(ms):
    """Runs a main loop for ms so that D-Bus round trips can complete."""
    loop = GLib.MainLoop.new(None, False)
    GLib.timeout_add(ms, lambda: (loop.quit(), False)[1])
    loop.run()


test_dbus = Gio.TestDBus.new(Gio.TestDBusFlags.NONE)
test_dbus.up()

try:
    menu = Gio.Menu()
    section = Gio.Menu()
    section.append("New", "app.new")
    section.append("Save & Close", "app.save-close")
    menu.append_section(None, section)
    submenu = Gio.Menu()
    submenu.append("Recent 1", "app.recent1")
    menu.append_submenu("Open Recent", submenu)

    actions = Gio.SimpleActionGroup.new()
    exporter = T.Exporter.new(menu, "app", actions, BUS, PATH)
    pump(500)
    importer = T.Importer.new(BUS, PATH)
    pump(500)

    model = importer.get_property("model")
    assert model is not None, "Importer gave no model: the typelib is unusable from GI"
    dump = T.print_string(model)
    for label in ("New", "Save &amp; Close", "Open Recent", "Recent 1"):
        assert label in dump, "%r missing from the imported model:\n%s" % (label, dump)

    reparsed = T.parse_one(dump, "")
    assert reparsed is not None, "parse_one returned nothing for its own print_string output"
    assert reparsed.get_n_items() == model.get_n_items(), (
        "items differ after a print/parse cycle:\n%s" % dump
    )

    importer.run_dispose()
    exporter.run_dispose()
    actions.run_dispose()
    pump(200)

    del model, reparsed, importer, exporter, actions, menu, section, submenu
    gc.collect()
finally:
    conn = Gio.bus_get_sync(Gio.BusType.SESSION, None)
    if not conn.is_closed():
        conn.close_sync(None)
    del conn
    gc.collect()
    test_dbus.down()

print("GIR bindings OK")
