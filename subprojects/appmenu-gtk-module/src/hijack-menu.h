/* SPDX-License-Identifier: LGPL-3.0-or-later */
#pragma once

#include <glib-object.h>

G_GNUC_INTERNAL void store_pre_hijacked_menu_bar();
G_GNUC_INTERNAL void hijack_menu_bar_class_vtable(GType type);
