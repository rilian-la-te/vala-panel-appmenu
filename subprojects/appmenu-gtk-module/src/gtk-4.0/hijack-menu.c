/* SPDX-License-Identifier: LGPL-3.0-or-later */


#include <glib-object.h>
#include <glib.h>
#include <gtk/gtk.h>

#include "appmenu-gtk-menu-shell.h"

#include "menu-shell-data.h"
#include "platform.h"
#include "support.h"
#include "window-data-priv.h"
#include "window-data.h"

static void gtk_window_disconnect_menu_shell(GtkWindow *window, GtkPopoverMenuBar *menu_shell)
{
	WindowData *window_data;
	MenuShellData *menu_shell_data;
	GMenuModel* source;

	g_return_if_fail(GTK_IS_WINDOW(window));
	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(menu_shell));

	menu_shell_data = gtk_menu_shell_get_menu_shell_data(GTK_WIDGET(menu_shell));
	source = gtk_popover_menu_bar_get_menu_model(menu_shell);

	g_warn_if_fail(window == menu_shell_data->window);

	window_data = gtk_window_get_window_data(menu_shell_data->window);

	if (window_data != NULL)
	{
		GSList *iter;
		guint i = 0;

		if (window_data->old_model != NULL)
			i++;

		for (iter = window_data->menus; iter != NULL; iter = g_slist_next(iter))
			if (G_MENU_MODEL(unity_gtk_menu_shell_get_source(iter->data)) ==
				source)
				break;

		if (iter != NULL)
		{
			g_menu_remove(window_data->menu_model, i);

			g_object_unref(iter->data);

			window_data->menus = g_slist_delete_link(window_data->menus, iter);
		}

		menu_shell_data->window = NULL;
	}
}

static void gtk_window_connect_menu_shell(GtkWindow *window, GtkPopoverMenuBar *menu_shell)
{
	MenuShellData *menu_shell_data;
	GMenuModel* source;

	g_return_if_fail(GTK_IS_WINDOW(window));
	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(menu_shell));

	menu_shell_data = gtk_menu_shell_get_menu_shell_data(GTK_WIDGET(menu_shell));
	source = gtk_popover_menu_bar_get_menu_model(menu_shell);

	if (window != menu_shell_data->window)
	{
		WindowData *window_data;

		if (menu_shell_data->window != NULL)
			gtk_window_disconnect_menu_shell(menu_shell_data->window, menu_shell);

		window_data = gtk_window_get_window_data(window);

		if (window_data != NULL)
		{
			GSList *iter;

			for (iter = window_data->menus; iter != NULL; iter = g_slist_next(iter))
				if (G_MENU_MODEL(unity_gtk_menu_shell_get_source(iter->data)) ==
				    source)
					break;

			if (iter == NULL)
			{
				UnityGtkMenuShell *shell =
				    unity_gtk_menu_shell_new(UNITY_GTK_ACTION_GROUP(window_data->action_group), source);

				g_menu_append_section(window_data->menu_model, NULL,
				                      G_MENU_MODEL(shell));

				window_data->menus = g_slist_append(window_data->menus, source);
			}
		}

		menu_shell_data->window = window;
	}
}

static void (*pre_hijacked_menu_bar_realize)(GtkWidget *widget);

static void (*pre_hijacked_menu_bar_unrealize)(GtkWidget *widget);

static void (*pre_hijacked_widget_size_allocate)(GtkWidget *widget, int width, int height,
                                                 int baseline);

static void (*pre_hijacked_menu_bar_size_allocate)(GtkWidget *widget, int width, int height,
                                                   int baseline);

static void (*pre_hijacked_menu_bar_snapshot)(GtkWidget *widget, GtkSnapshot *snapshot);

static void (*pre_hijacked_menu_bar_measure)(GtkWidget *widget, GtkOrientation orientation,
                                             int for_size, int *minimum, int *natural,
                                             int *minimum_baseline, int *natural_baseline);

static void hijacked_menu_bar_realize(GtkWidget *widget)
{
	GtkRoot *window;

	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(widget));

	if (pre_hijacked_menu_bar_realize != NULL)
		(*pre_hijacked_menu_bar_realize)(widget);

	window = gtk_widget_get_root(widget);

	if (GTK_IS_WINDOW(window))
		gtk_window_connect_menu_shell((GtkWindow *)window, GTK_POPOVER_MENU_BAR(widget));

	gtk_widget_connect_settings(widget);
}

static void hijacked_menu_bar_unrealize(GtkWidget *widget)
{
	MenuShellData *menu_shell_data;

	if (widget == NULL || !GTK_IS_POPOVER_MENU_BAR(widget))
		return;

	menu_shell_data = gtk_menu_shell_get_menu_shell_data(widget);

	gtk_widget_disconnect_settings(widget);

	if (menu_shell_data != NULL && menu_shell_data_has_window(menu_shell_data))
		gtk_window_disconnect_menu_shell(menu_shell_data_get_window(menu_shell_data),
		                                 GTK_POPOVER_MENU_BAR(widget));

	if (pre_hijacked_menu_bar_unrealize != NULL)
		pre_hijacked_menu_bar_unrealize(widget);
}

static void hijacked_menu_bar_size_allocate(GtkWidget *widget, int width, int height, int baseline)
{
	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(widget));

	if (gtk_widget_shell_shows_menubar(widget))
	{
		/*
		 * We manually assign an empty allocation to the menu bar to
		 * prevent the container from attempting to draw it at all.
		 */
		if (pre_hijacked_widget_size_allocate != NULL)
			pre_hijacked_widget_size_allocate(widget, 0, 0, baseline);
	}
	else if (pre_hijacked_menu_bar_size_allocate != NULL)
		pre_hijacked_menu_bar_size_allocate(widget, width, height, baseline);
}

static void hijacked_menu_bar_measure(GtkWidget *widget, GtkOrientation orientation, int for_size,
                                      int *minimum, int *natural, int *minimum_baseline,
                                      int *natural_baseline)
{
	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(widget));

	if (pre_hijacked_menu_bar_measure != NULL)
		pre_hijacked_menu_bar_measure(widget, orientation, for_size, minimum, natural,
		                              minimum_baseline, natural_baseline);

	if (gtk_widget_shell_shows_menubar(widget))
	{
		if (minimum)
			*minimum = 0;
		if (natural)
			*natural = 0;
		if (minimum_baseline)
			*minimum_baseline = -1;
		if (natural_baseline)
			*natural_baseline = -1;
	}
}

static void hijacked_menu_bar_snapshot(GtkWidget *widget, GtkSnapshot *snapshot)
{
	if (gtk_widget_shell_shows_menubar(widget))
		return;

	if (pre_hijacked_menu_bar_snapshot != NULL)
		pre_hijacked_menu_bar_snapshot(widget, snapshot);
}

G_GNUC_INTERNAL void hijack_menu_bar_class_vtable(GType type)
{
	GtkWidgetClass *widget_class = g_type_class_ref(type);
	GType *children;
	guint n;
	guint i;

	if (widget_class == NULL)
		return;

	/* This fixes lp:1113008. */
	widget_class->root = NULL;
	widget_class->unroot = NULL;

	if (widget_class->realize == pre_hijacked_menu_bar_realize)
		widget_class->realize = hijacked_menu_bar_realize;

	if (widget_class->unrealize == pre_hijacked_menu_bar_unrealize)
		widget_class->unrealize = hijacked_menu_bar_unrealize;

	if (widget_class->size_allocate == pre_hijacked_menu_bar_size_allocate)
		widget_class->size_allocate = hijacked_menu_bar_size_allocate;

	if (widget_class->measure == pre_hijacked_menu_bar_measure)
		widget_class->measure = hijacked_menu_bar_measure;

	if (widget_class->snapshot == pre_hijacked_menu_bar_snapshot)
		widget_class->snapshot = hijacked_menu_bar_snapshot;

	children = g_type_children(type, &n);

	for (i = 0; i < n; i++)
		hijack_menu_bar_class_vtable(children[i]);

	g_free(children);
	g_type_class_unref(widget_class);
}

G_GNUC_INTERNAL void store_pre_hijacked_menu_bar()
{
	GtkWidgetClass *widget_class;

	/* store the base GtkWidget size_allocate vfunc */
	widget_class = g_type_class_ref(GTK_TYPE_WIDGET);
	if (widget_class != NULL)
	{
		pre_hijacked_widget_size_allocate = widget_class->size_allocate;
		g_type_class_unref(widget_class);
	}

	/* intercept size request and allocate vcalls on GtkMenuBar (for hiding) */
	widget_class = g_type_class_ref(GTK_TYPE_POPOVER_MENU_BAR);
	if (widget_class != NULL)
	{
		pre_hijacked_menu_bar_realize       = widget_class->realize;
		pre_hijacked_menu_bar_unrealize     = widget_class->unrealize;
		pre_hijacked_menu_bar_size_allocate = widget_class->size_allocate;
		pre_hijacked_menu_bar_measure       = widget_class->measure;
		pre_hijacked_menu_bar_snapshot      = widget_class->snapshot;
		g_type_class_unref(widget_class);
	}
}
