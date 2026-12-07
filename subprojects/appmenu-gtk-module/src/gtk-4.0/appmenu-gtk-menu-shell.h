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

/* The source model that owns @model (the model whose item links @model out), or
 * %NULL when @model is not a proxy built by this type or is the outermost one. */
G_GNUC_INTERNAL GMenuModel *unity_gtk_menu_shell_source_parent(GMenuModel *model);
G_END_DECLS
