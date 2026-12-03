#!/usr/bin/env python3
# SPDX-License-Identifier: LGPL-3.0-or-later

import ctypes
import sys

import gi

gi.require_version("Gtk", "4.0")

from gi.repository import Gdk, Gtk  # noqa: E402

BACKEND_MARKER_TYPE = "LoaderTestBackend"
NO_DISPLAY_EXIT = 77


def payload_installed():
    gobject = ctypes.CDLL(None)
    gobject.g_type_from_name.restype = ctypes.c_size_t
    gobject.g_type_from_name.argtypes = [ctypes.c_char_p]
    return bool(gobject.g_type_from_name(BACKEND_MARKER_TYPE.encode()))


def main():
    Gtk.init_check()

    if Gdk.Display.get_default() is None:
        return NO_DISPLAY_EXIT

    return 0 if payload_installed() else 1


if __name__ == "__main__":
    sys.exit(main())
