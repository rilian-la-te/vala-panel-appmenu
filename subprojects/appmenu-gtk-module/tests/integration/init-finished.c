/* SPDX-License-Identifier: LGPL-3.0-or-later */
#include "test-helper.h"

static gboolean state_ready           = FALSE;
static gboolean saw_show_before_ready = FALSE;
static gboolean saw_show_after_ready  = FALSE;
static guint    show_calls            = 0;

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
	g_setenv("GSK_RENDERER", "cairo", TRUE);
	GMenu *model  = g_menu_new();
	GMenu *go_sub = g_menu_new();
	g_menu_append(go_sub, "Home", "app.home");
	GMenuItem *go_item = g_menu_item_new_submenu("Go", G_MENU_MODEL(go_sub));
	g_menu_item_set_attribute(go_item, G_MENU_ATTRIBUTE_SUBMENU_ACTION, "s", "app.submenu");
	g_menu_append_item(model, go_item);
	g_object_unref(go_item);
	g_object_unref(go_sub);

	GtkWidget *menubar = g_object_ref_sink(gtk_popover_menu_bar_new_from_model(G_MENU_MODEL(model)));

	GSimpleActionGroup *actions = g_simple_action_group_new();
	GSimpleAction *submenu      = g_simple_action_new_stateful("submenu", NULL,
	                                                          g_variant_new_boolean(FALSE));
	g_signal_connect(submenu, "change-state", G_CALLBACK(on_submenu_show), NULL);
	g_action_map_add_action(G_ACTION_MAP(actions), G_ACTION(submenu));
	g_object_unref(submenu);
	gtk_widget_insert_action_group(menubar, "app", G_ACTION_GROUP(actions));
	settle(100);

	state_ready           = FALSE;
	saw_show_before_ready = FALSE;
	saw_show_after_ready  = FALSE;
	show_calls            = 0;

	UnityGtkActionGroup *unity_actions = unity_gtk_action_group_new(menubar);
	GMenuModel         *shell = G_MENU_MODEL(unity_gtk_menu_shell_new(unity_actions,
	                                                                  G_MENU_MODEL(model)));
	g_assert_cmpint(g_menu_model_get_n_items(shell), == , (1));
	GtkWidget *monitor = gtk_popover_menu_bar_new_from_model(shell);
	gtk_widget_insert_action_group(monitor, "unity", G_ACTION_GROUP(unity_actions));
	settle(300);
	state_ready = TRUE;
	g_assert_false(saw_show_before_ready);

	/* GTK3: gtk_widget_show(go_submenu). GTK4: activating the "Go" bar item asks the
	 * submenu-action to open its submenu. */
	GtkWidget *go = NULL;
	for (GtkWidget *w = gtk_widget_get_first_child(monitor); w != NULL;
	     w           = gtk_widget_get_next_sibling(w))
	{
		GtkWidget *label = gtk_widget_get_first_child(w);
		if (!GTK_IS_LABEL(label))
			continue;
		g_autofree char *text = g_strdup(gtk_label_get_text(GTK_LABEL(label)));
		if (text && g_str_equal(text, "Go"))
		{
			go = w;
			break;
		}
	}
	GtkWidget *win = gtk_window_new();
	gtk_window_set_child(GTK_WINDOW(win), monitor);
	gtk_widget_set_visible(win, FALSE);
	gtk_widget_realize(win);
	g_assert_nonnull(go);
	gboolean activated = gtk_widget_activate(go);
	g_printerr("activated=%d\n", activated);
	settle(300);
	g_assert_cmpuint(show_calls, >, 0);
	g_assert_true(saw_show_after_ready);
	g_assert_false(saw_show_before_ready);

	gtk_window_destroy(GTK_WINDOW(win));
	g_object_unref(shell);
	g_object_unref(unity_actions);
	g_object_unref(menubar);
	g_object_unref(actions);
	g_object_unref(model);
	settle(300);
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
	    G_MENU_MODEL(unity_gtk_menu_shell_new(menubar));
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
