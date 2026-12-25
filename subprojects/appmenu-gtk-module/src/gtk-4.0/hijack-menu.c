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

				window_data->menus = g_slist_append(window_data->menus, shell);
			}
		}

		menu_shell_data->window = window;
	}
}

static G_DEFINE_QUARK(menu_bar_layout_manager, menu_bar_layout_manager);

/* GTK asks the layout manager of a widget for its size, if it has one, instead of the measure and
 * size_allocate vfuncs: a hidden menu bar can't have it, or it would leave an empty row */
static void menu_bar_sync_layout_manager(GtkWidget *widget)
{
	GtkLayoutManager *current = gtk_widget_get_layout_manager(widget);

	if (gtk_widget_shell_shows_menubar(widget))
	{
		if (current == NULL)
			return;

		g_object_set_qdata_full(G_OBJECT(widget),
		                        menu_bar_layout_manager_quark(),
		                        g_object_ref(current),
		                        g_object_unref);
		gtk_widget_set_layout_manager(widget, NULL);
	}
	else if (current == NULL)
	{
		GtkLayoutManager *saved =
		    g_object_steal_qdata(G_OBJECT(widget), menu_bar_layout_manager_quark());

		/* Takes the reference */
		if (saved != NULL)
			gtk_widget_set_layout_manager(widget, saved);
	}
}

static void on_shell_shows_menubar_changed(G_GNUC_UNUSED GObject *settings,
                                           G_GNUC_UNUSED GParamSpec *pspec, gpointer widget)
{
	menu_bar_sync_layout_manager(widget);
}

static void (*pre_hijacked_menu_bar_root)(GtkWidget *widget);

static void (*pre_hijacked_menu_bar_map)(GtkWidget *widget);

static void (*pre_hijacked_menu_bar_unmap)(GtkWidget *widget);

static void (*pre_hijacked_widget_size_allocate)(GtkWidget *widget, int width, int height,
                                                 int baseline);

static void (*pre_hijacked_menu_bar_size_allocate)(GtkWidget *widget, int width, int height,
                                                   int baseline);

static void (*pre_hijacked_menu_bar_snapshot)(GtkWidget *widget, GtkSnapshot *snapshot);

static void (*pre_hijacked_menu_bar_measure)(GtkWidget *widget, GtkOrientation orientation,
                                             int for_size, int *minimum, int *natural,
                                             int *minimum_baseline, int *natural_baseline);

static void hijacked_menu_bar_root(GtkWidget *widget)
{
	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(widget));

	if (pre_hijacked_menu_bar_root != NULL)
		(*pre_hijacked_menu_bar_root)(widget);

	/* Before the window is measured for the first time */
	menu_bar_sync_layout_manager(widget);
}

static void hijacked_menu_bar_map(GtkWidget *widget)
{
	GtkRoot *window;

	g_return_if_fail(GTK_IS_POPOVER_MENU_BAR(widget));

	window = gtk_widget_get_root(widget);

	if (GTK_IS_WINDOW(window))
		gtk_window_connect_menu_shell((GtkWindow *)window, GTK_POPOVER_MENU_BAR(widget));

	/* The setting may have changed while it was unmapped */
	menu_bar_sync_layout_manager(widget);
	gtk_widget_connect_settings(widget);

	/* Disconnected by gtk_widget_disconnect_settings() */
	g_signal_connect(gtk_widget_get_settings(widget),
	                 "notify::gtk-shell-shows-menubar",
	                 G_CALLBACK(on_shell_shows_menubar_changed),
	                 widget);

	if (pre_hijacked_menu_bar_map != NULL)
		(*pre_hijacked_menu_bar_map)(widget);
}

static void hijacked_menu_bar_unmap(GtkWidget *widget)
{
	MenuShellData *menu_shell_data;

	if (widget == NULL || !GTK_IS_POPOVER_MENU_BAR(widget))
		return;

	menu_shell_data = gtk_menu_shell_get_menu_shell_data(widget);

	gtk_widget_disconnect_settings(widget);

	if (menu_shell_data != NULL && menu_shell_data_has_window(menu_shell_data))
		gtk_window_disconnect_menu_shell(menu_shell_data_get_window(menu_shell_data),
		                                 GTK_POPOVER_MENU_BAR(widget));

	if (pre_hijacked_menu_bar_unmap != NULL)
		pre_hijacked_menu_bar_unmap(widget);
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

	if (widget_class->root == pre_hijacked_menu_bar_root)
		widget_class->root = hijacked_menu_bar_root;

	if (widget_class->map == pre_hijacked_menu_bar_map)
		widget_class->map = hijacked_menu_bar_map;

	if (widget_class->unmap == pre_hijacked_menu_bar_unmap)
		widget_class->unmap = hijacked_menu_bar_unmap;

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
		pre_hijacked_menu_bar_root      = widget_class->root;
		pre_hijacked_menu_bar_map       = widget_class->map;
		pre_hijacked_menu_bar_unmap     = widget_class->unmap;
		pre_hijacked_menu_bar_size_allocate = widget_class->size_allocate;
		pre_hijacked_menu_bar_measure       = widget_class->measure;
		pre_hijacked_menu_bar_snapshot      = widget_class->snapshot;
		g_type_class_unref(widget_class);
	}
}
