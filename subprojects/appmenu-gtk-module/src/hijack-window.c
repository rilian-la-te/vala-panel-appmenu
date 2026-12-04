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

#include <gtk/gtk.h>
#include <glib-object.h>
#include <glib.h>

#include "window-data.h"
#include "hijack-window.h"
#include "platform.h"

static void (*pre_hijacked_window_realize)(GtkWidget *widget);

static void (*pre_hijacked_window_unrealize)(GtkWidget *widget);

#if GTK_MAJOR_VERSION > 2
static void (*pre_hijacked_application_window_realize)(GtkWidget *widget);
#endif

static void hijacked_window_realize(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_WINDOW(widget));

	GdkDisplay *display = gdk_display_get_default();
#if GTK_MAJOR_VERSION < 4
	GdkScreen *screen      = gtk_widget_get_screen(widget);
	GdkVisual *visual      = gdk_screen_get_rgba_visual(screen);
	GdkWindowTypeHint hint = gtk_window_get_type_hint((GtkWindow *)widget);
	bool is_hint_viable =
	    ((hint == GDK_WINDOW_TYPE_HINT_NORMAL) || (hint == GDK_WINDOW_TYPE_HINT_DIALOG));
	if (visual && (hint == GDK_WINDOW_TYPE_HINT_DND))
		gtk_widget_set_visual(widget, visual);
#else
	bool is_hint_viable = true;
#endif

	if (pre_hijacked_window_realize != NULL)
		pre_hijacked_window_realize(widget);

	if (is_hint_viable && display)
		gtk_window_get_window_data((GtkWindow *)widget);
}

static void hijacked_window_unrealize(GtkWidget *widget)
{
	if (widget == NULL || !GTK_IS_WINDOW(widget))
		return;

	if (pre_hijacked_window_unrealize != NULL)
		pre_hijacked_window_unrealize(widget);

	g_object_set_qdata(G_OBJECT(widget), window_data_quark(), NULL);
}

#if GTK_MAJOR_VERSION > 2
static void hijacked_application_window_realize(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_APPLICATION_WINDOW(widget));
	GdkDisplay *display = gdk_display_get_default();

	if (pre_hijacked_application_window_realize != NULL)
		pre_hijacked_application_window_realize(widget);

	if (display != NULL)
		gtk_window_get_window_data((GtkWindow *)widget);
}
#endif

G_GNUC_INTERNAL void hijack_window_class_vtable(GType type)
{
	GtkWidgetClass *widget_class = g_type_class_ref(type);
	GType *children;
	guint n;
	guint i;

	if (widget_class == NULL)
		return;

	if (widget_class->realize == pre_hijacked_window_realize)
		widget_class->realize = hijacked_window_realize;

#if GTK_MAJOR_VERSION > 2
	if (widget_class->realize == pre_hijacked_application_window_realize)
		widget_class->realize = hijacked_application_window_realize;
#endif

	if (widget_class->unrealize == pre_hijacked_window_unrealize)
		widget_class->unrealize = hijacked_window_unrealize;

	children = g_type_children(type, &n);

	for (i = 0; i < n; i++)
		hijack_window_class_vtable(children[i]);

	g_free(children);
	g_type_class_unref(widget_class);
}

G_GNUC_INTERNAL void store_pre_hijacked_window()
{
	GtkWidgetClass *widget_class;

#if GTK_MAJOR_VERSION > 2
	/* store the base GtkApplicationWindow realize vfunc */
	widget_class = g_type_class_ref(GTK_TYPE_APPLICATION_WINDOW);
	if (widget_class != NULL)
	{
		pre_hijacked_application_window_realize = widget_class->realize;
		g_type_class_unref(widget_class);
	}
#endif

	/* intercept window realize vcalls on GtkWindow */
	widget_class = g_type_class_ref(GTK_TYPE_WINDOW);
	if (widget_class != NULL)
	{
		pre_hijacked_window_realize   = widget_class->realize;
		pre_hijacked_window_unrealize = widget_class->unrealize;
		hijack_window_class_vtable(GTK_TYPE_WINDOW);
		g_type_class_unref(widget_class);
	}
}
