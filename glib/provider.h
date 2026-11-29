// SPDX-License-Identifier: LGPL-3.0-or-later

#pragma once

#include <gio/gio.h>

G_BEGIN_DECLS

G_DECLARE_FINAL_TYPE(GlobalMenuProvider, global_menu_provider, GLOBAL_MENU, PROVIDER, GObject)

/**
 * GlobalMenuTitleFilter:
 * @pid: PID for filter
 * @class_name: (nullable): window class name or app_id on Wayland
 * @window_name: (nullable): window title
 *
 * Returns: (transfer full) (nullable): string for appmenu to name a menu for
 */
typedef char* (*GlobalMenuTitleFilter) (int64_t pid, const char* class_name, const char* window_name);

/**
 * global_menu_provider_new:
 *
 * Creates a new #GlobalMenuProvider instance.
 *
 * Returns: (transfer full): a newly created #GlobalMenuProvider.
 */
GlobalMenuProvider *global_menu_provider_new(void);

/**
 * global_menu_provider_get_menu:
 * @self: a #GlobalMenuProvider
 *
 * Gets the menu model exposed by @self.
 *
 * The returned object is owned by @self and must not be freed by the caller.
 * The return value may be %NULL if no menu is currently available.
 *
 * Returns: (transfer none) (nullable): the #GMenuModel for @self,
 *   or %NULL. Do not free.
 */
GMenuModel *global_menu_provider_get_menu(GlobalMenuProvider *self);

/**
 * global_menu_provider_get_actions:
 * @self: a #GlobalMenuProvider
 *
 * Gets the mapping of action names to action groups used by @self.
 *
 * The returned hash table is owned by @self and must not be modified or
 * freed by the caller. Keys are unowned strings (the table does not
 * own them), and values are #GActionGroup instances which may be %NULL.
 * The return value may be %NULL if no actions are currently available.
 *
 * Returns: (transfer none) (nullable) (element-type utf8 Gio.ActionGroup):
 *   a #GHashTable mapping action names to #GActionGroup, or %NULL.
 *   Do not modify or free.
 */
GHashTable *global_menu_provider_get_actions(GlobalMenuProvider *self);

/**
 * global_menu_provider_set_title_filter:
 * @self: a #GlobalMenuProvider
 * @filter: (scope call) (nullable): функция фильтрации
 */
void global_menu_provider_set_title_filter(GlobalMenuProvider *self, GlobalMenuTitleFilter filter);

/**
 * global_menu_set_wayland_display:
 * @display: (nullable): the host's `struct wl_display`, or %NULL
 *
 * Gives the library the Wayland connection the host already has, for
 * backends that talk to the compositor. Call it before creating a
 * #GlobalMenuProvider. Without it those backends open their own connection.
 */
void global_menu_set_wayland_display(gpointer display);

G_END_DECLS
