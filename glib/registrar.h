// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <gio/gio.h>

G_BEGIN_DECLS

G_DECLARE_FINAL_TYPE(AppmenuRegistrar, appmenu_registrar, APPMENU, REGISTRAR, GObject)

void appmenu_registrar_get_menu_for_window(AppmenuRegistrar *self, uint window, char** name, char** path);

G_END_DECLS
