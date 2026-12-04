/* SPDX-License-Identifier: LGPL-3.0-or-later */

#include "menu-shell-data.h"

G_GNUC_INTERNAL G_DEFINE_QUARK(menu_shell_data, menu_shell_data);
G_DEFINE_BOXED_TYPE(MenuShellData, menu_shell_data, (GBoxedCopyFunc)menu_shell_data_copy,
                    (GBoxedFreeFunc)menu_shell_data_free);

G_GNUC_INTERNAL MenuShellData *menu_shell_data_new(void)
{
	return g_slice_new0(MenuShellData);
}

G_GNUC_INTERNAL void menu_shell_data_free(gpointer data)
{
	if (data != NULL)
		g_slice_free(MenuShellData, data);
}

G_GNUC_INTERNAL MenuShellData *menu_shell_data_copy(MenuShellData *source)
{
	MenuShellData *ret = menu_shell_data_new();
	ret->window        = source->window;
	return ret;
}

G_GNUC_INTERNAL bool menu_shell_data_has_window(MenuShellData *source)
{
	return source->window != NULL;
}

G_GNUC_INTERNAL GtkWindow *menu_shell_data_get_window(MenuShellData *source)
{
	return source->window;
}

G_GNUC_INTERNAL MenuShellData *gtk_menu_shell_get_menu_shell_data(GtkWidget *menu_shell)
{
	MenuShellData *menu_shell_data;

	menu_shell_data = g_object_get_qdata(G_OBJECT(menu_shell), menu_shell_data_quark());

	if (menu_shell_data == NULL)
	{
		menu_shell_data = menu_shell_data_new();

		g_object_set_qdata_full(G_OBJECT(menu_shell),
		                        menu_shell_data_quark(),
		                        menu_shell_data,
		                        menu_shell_data_free);
	}

	return menu_shell_data;
}