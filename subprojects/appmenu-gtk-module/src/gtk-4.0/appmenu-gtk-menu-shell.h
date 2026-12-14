/* SPDX-License-Identifier: LGPL-3.0-or-later */
#pragma once

#include <gio/gio.h>

#include "appmenu-gtk-action-group.h"

G_BEGIN_DECLS

G_DECLARE_FINAL_TYPE(UnityGtkMenuShell, unity_gtk_menu_shell,
                     UNITY_GTK, MENU_SHELL, GMenuModel)

/* A #GMenuModel that mirrors @source but rewrites the action names it exposes
 * through "action" and "submenu-action" into the monitor names used by @group,
 * and hands out proxy models instead of the child models of @source. */
G_GNUC_INTERNAL UnityGtkMenuShell *
unity_gtk_menu_shell_new(UnityGtkActionGroup *group, GMenuModel *source);
GMenuModel* unity_gtk_menu_shell_get_source(UnityGtkMenuShell* self);
G_END_DECLS
