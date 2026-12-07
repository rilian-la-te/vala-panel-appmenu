/* SPDX-License-Identifier: LGPL-3.0-or-later */
#include "test-helper.h"

static gboolean state_ready           = FALSE;
static gboolean saw_show_before_ready = FALSE;
static gboolean saw_show_after_ready  = FALSE;
static guint    show_calls            = 0;

// static GMenuModel *build_source_model(void)
// {
// 	GMenu *menu = g_menu_new();

// 	/* Section 1: plain items. */
// 	{
// 		GMenu *s = g_menu_new();
// 		g_menu_append(s, "New", "app.new");
// 		g_menu_append(s, "Open", "app.open");
// 		g_menu_append(s, "Save", "app.save");
// 		g_menu_append_section(menu, NULL, G_MENU_MODEL(s));
// 		g_object_unref(s);
// 	}

// 	/* Section 2: submenu + a plain item. */
// 	{
// 		GMenu *s      = g_menu_new();
// 		GMenu *recent = g_menu_new();
// 		g_menu_append(recent, "Recent 1", "app.recent1");
// 		g_menu_append(recent, "Recent 2", "app.recent2");
// 		g_menu_append_submenu(s, "Recent", G_MENU_MODEL(recent));
// 		g_object_unref(recent);
// 		g_menu_append(s, "Quit", "app.quit");
// 		g_menu_append_section(menu, NULL, G_MENU_MODEL(s));
// 		g_object_unref(s);
// 	}

// 	/* Section 3: a single item. */
// 	{
// 		GMenu *s = g_menu_new();
// 		g_menu_append(s, "Help", "app.help");
// 		g_menu_append_section(menu, NULL, G_MENU_MODEL(s));
// 		g_object_unref(s);
// 	}

// 	return G_MENU_MODEL(menu);
// }

#if GTK_MAJOR_VERSION == 4
static void on_submenu_show(GAction *submenu, GVariant* param, void* data)
#else
static void on_submenu_show(GtkWidget *submenu, gpointer data)
#endif
{
	(void)submenu;
	(void)data;
	show_calls++;
	if (state_ready)
		saw_show_after_ready = TRUE;
	else
		saw_show_before_ready = TRUE;
}

G_GNUC_INTERNAL void test_func(void)
{
#if GTK_MAJOR_VERSION == 4
	// GtkWidget *menubar    = gtk_popover_menu_bar_new_from_model();
	return;
#else
	GtkWidget *menubar    = gtk_menu_bar_new();
	GtkWidget *go_item    = gtk_menu_item_new_with_label("Go");
	GtkWidget *go_submenu = gtk_menu_new();
	GtkWidget *home_item  = gtk_menu_item_new_with_label("Home");

	gtk_menu_shell_append(GTK_MENU_SHELL(go_submenu), home_item);
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(go_item), go_submenu);
	gtk_menu_shell_append(GTK_MENU_SHELL(menubar), go_item);

	state_ready           = FALSE;
	saw_show_before_ready = FALSE;
	saw_show_after_ready  = FALSE;
	show_calls            = 0;
	g_signal_connect(go_submenu, "show",
	                 G_CALLBACK(on_submenu_show), NULL);

	GMenuModel *shell =
	    G_MENU_MODEL(unity_gtk_menu_shell_new(GTK_MENU_SHELL(menubar)));
	(void)g_menu_model_get_n_items(shell);
	state_ready = TRUE;
	g_assert_false(saw_show_before_ready);
	gtk_widget_show(go_submenu);
	g_assert_cmpuint(show_calls, >, 0);
	g_assert_true(saw_show_after_ready);
	g_assert_false(saw_show_before_ready);

	g_object_unref(shell);
	gtk_widget_destroy(menubar);
#endif
}
