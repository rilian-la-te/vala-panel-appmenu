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

#include <gmodule.h>
#include <gtk/gtk.h>

#include "hijack-menu.h"
#include "hijack-window.h"
#include "support.h"

const gchar *g_module_check_init(GModule *module)
{
	g_module_make_resident(module);
	return NULL;
}

static void install_hooks(void)
{
	if (gtk_module_should_run())
	{
		watch_registrar_dbus();
		store_pre_hijacked_window();
		store_pre_hijacked_menu_bar();
		hijack_window_class_vtable(GTK_TYPE_WINDOW);
		hijack_menu_bar_class_vtable(GTK_TYPE_POPOVER_MENU_BAR);
	}
}

static void on_default_display(GdkDisplayManager *manager, G_GNUC_UNUSED GParamSpec *pspec, G_GNUC_UNUSED gpointer data)
{
	if (!gdk_display_manager_get_default_display(manager))
		return;

	g_signal_handlers_disconnect_by_func(manager, G_CALLBACK(on_default_display), NULL);
	install_hooks();
}

/* GTK loads its immodules before it opens the display, and the backends need one */
void gtk_module_init(void)
{
	if (gdk_display_get_default())
		install_hooks();
	else
		g_signal_connect(gdk_display_manager_get(), "notify::default-display", G_CALLBACK(on_default_display), NULL);
}
