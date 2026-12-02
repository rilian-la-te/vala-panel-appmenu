/*
 * appmenu-gtk-module
 * Copyright 2012 Canonical Ltd.
 * Copyright (C) 2015-2017 Konstantin Pugin <ria.freelander@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors: Ryan Lortie <desrt@desrt.ca>
 *          William Hua <william.hua@canonical.com>
 *          Konstantin Pugin <ria.freelander@gmail.com>
 *          Lester Carballo Perez <lestcape@gmail.com>
 */

#include "datastructs.h"
#include "datastructs-private.h"
#include "platform.h"

G_GNUC_INTERNAL G_DEFINE_QUARK(window_data, window_data);
G_DEFINE_BOXED_TYPE(WindowData, window_data, (GBoxedCopyFunc)window_data_copy,
                    (GBoxedFreeFunc)window_data_free);

G_GNUC_INTERNAL WindowData *window_data_new(void)
{
	return g_slice_new0(WindowData);
}

G_GNUC_INTERNAL void window_data_free(gpointer data)
{
	WindowData *window_data = data;

	if (window_data != NULL)
	{
		GDBusConnection *session = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);

		if (window_data->action_group_export_id)
			g_dbus_connection_unexport_action_group(session,
			                                        window_data
			                                            ->action_group_export_id);

		if (window_data->menu_model_export_id)
			g_dbus_connection_unexport_menu_model(session,
			                                      window_data->menu_model_export_id);
		if (window_data->exporter)
			g_object_unref(window_data->exporter);

		if (window_data->action_group != NULL)
			g_object_unref(window_data->action_group);

		if (window_data->menu_model != NULL)
			g_object_unref(window_data->menu_model);

		if (window_data->old_model != NULL)
			g_object_unref(window_data->old_model);

		if (window_data->menus != NULL)
			g_slist_free_full(window_data->menus, g_object_unref);

		g_slice_free(WindowData, window_data);
	}
}

G_GNUC_INTERNAL WindowData *window_data_copy(WindowData *source)
{
	WindowData *ret             = window_data_new();
	ret->action_group_export_id = source->action_group_export_id;
	ret->menu_model_export_id   = source->menu_model_export_id;
	if (source->exporter)
		ret->exporter = g_object_ref(source->exporter);
	if (source->action_group != NULL)
		ret->action_group = g_object_ref(source->action_group);

	if (source->menu_model != NULL)
		ret->menu_model = g_object_ref(source->menu_model);

	if (source->old_model != NULL)
		ret->old_model = g_object_ref(source->old_model);

	if (source->menus != NULL)
		ret->menus = g_slist_copy_deep(source->menus, (GCopyFunc)g_object_ref, NULL);

	return ret;
}

G_GNUC_INTERNAL WindowData *gtk_window_get_window_data(GtkWindow *window)
{
	g_return_val_if_fail(GTK_IS_WINDOW(window), NULL);
#if GTK_MAJOR_VERSION > 3
	GdkSurface* gdk_win = gtk_native_get_surface(GTK_NATIVE(window));
#else
	GdkWindow* gdk_win = gtk_widget_get_window((GtkWidget*)window);
#endif

	if(!gdk_win)
		g_info("There is no GdkWindow for requested GtkWindow. It is likely caused by Wayland first attempt.");

	return backend_get_window_data(window);
}
