/* SPDX-License-Identifier: LGPL-3.0-or-later */
#pragma once

#include <gtk/gtk.h>
#include <stdbool.h>

struct _MenuShellData
{
	GtkWindow *window;
};

typedef struct _MenuShellData MenuShellData;

G_GNUC_INTERNAL MenuShellData *menu_shell_data_new(void);
G_GNUC_INTERNAL MenuShellData *menu_shell_data_copy(MenuShellData *source);
G_GNUC_INTERNAL MenuShellData *gtk_menu_shell_get_menu_shell_data(GtkMenuShell *menu_shell);
G_GNUC_INTERNAL bool menu_shell_data_has_window(MenuShellData *source);
G_GNUC_INTERNAL GtkWindow *menu_shell_data_get_window(MenuShellData *source);
G_GNUC_INTERNAL void menu_shell_data_free(gpointer data);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(MenuShellData, menu_shell_data_free);

G_GNUC_INTERNAL void gtk_window_connect_menu_shell(GtkWindow *window, GtkMenuShell *menu_shell);
G_GNUC_INTERNAL void gtk_window_disconnect_menu_shell(GtkWindow *window, GtkMenuShell *menu_shell);