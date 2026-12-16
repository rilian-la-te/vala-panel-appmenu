/* SPDX-License-Identifier: LGPL-3.0-or-later */
/*
 * radio-widget-frozen: reproduce the deadbeef "two radio items active at
 * once" mechanism end-to-end.
 *
 * deadbeef drives its shuffle/repeat menus out of shared GtkRadioMenuItem
 * groups that are toggled *only* through gtk_check_menu_item_set_active() --
 * there is no GtkAction or GAction behind them. In GTK3 a GtkRadioMenuItem
 * never emits "notify::active", so a parser that refreshes a radio group's
 * exported toggle-state solely from that notify is deaf to these switches:
 * the wire stays frozen on the initially-active member and the panel keeps
 * showing a member (or a whole stale group) as active after the source has
 * moved on -- which is exactly how two items can appear active.
 *
 * This test builds that exact widget configuration (two independent shared
 * radio groups), exports it through the real parser -> exporter pipeline over
 * the bus, and asserts that every widget-driven selection change reaches the
 * bus as a com.canonical.dbusmenu ItemsPropertiesUpdated (toggle-state)
 * update.
 *
 * GTK3-only: GtkRadioMenuItem (and the widget menubar this harness relies on)
 * does not exist in the GTK4 parser.
 */
#include "test-helper.h"

#if GTK_MAJOR_VERSION == 3

static int wire_props;

static void wire_signal_cb(GDBusConnection *conn, const char *sender, const char *objpath,
                           const char *iface, const char *signal, GVariant *params,
                           gpointer user_data)
{
	(void)conn;
	(void)sender;
	(void)objpath;
	(void)iface;
	(void)params;
	(void)user_data;

	if (g_strcmp0(signal, "ItemsPropertiesUpdated") == 0)
		wire_props++;
}

static int wire_tap_count(void)
{
	return wire_props;
}

static gulong wire_sub_id;

static void wire_tap_subscribe(GDBusConnection *conn, const char *bus, const char *objpath)
{
	wire_sub_id =
	    g_dbus_connection_signal_subscribe(conn,
	                                       bus,
	                                       "com.canonical.dbusmenu",
	                                       "ItemsPropertiesUpdated",
	                                       objpath,
	                                       NULL,
	                                       G_DBUS_SIGNAL_FLAGS_NONE,
	                                       wire_signal_cb,
	                                       NULL,
	                                       NULL);
}

static void wire_tap_unsubscribe(GDBusConnection *conn)
{
	if (wire_sub_id != 0)
	{
		g_dbus_connection_signal_unsubscribe(conn, wire_sub_id);
		wire_sub_id = 0;
	}
}

static void
append_group(GtkWidget *menu, const char *const *labels, guint n, GtkWidget **out)
{
	GSList *grp = NULL;
	for (guint i = 0; i < n; i++)
	{
		GtkWidget *w = gtk_radio_menu_item_new_with_label(grp, labels[i]);
		grp = gtk_radio_menu_item_get_group(GTK_RADIO_MENU_ITEM(w));
		gtk_menu_shell_append(GTK_MENU_SHELL(menu), w);
		out[i] = w;
		/* Initial selection, as the app sets it up at startup. */
		if (i == 0)
			gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(w), TRUE);
	}
}

/* Switch @w active and report how many ItemsPropertiesUpdated batches the
 * exporter emitted while settling. A frozen wire emits none. */
static int
switch_radio(GtkWidget *w)
{
	int before = wire_tap_count();
	gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(w), TRUE);
	settle(400);
	return wire_tap_count() - before;
}

void test_func(void)
{
	static const char *const order[] = { "Linear", "Shuffle", "Random", "Albums" };
	static const char *const loop[]  = { "Loop all", "Repeat one", "No repeat" };

	GtkWidget *order_w[G_N_ELEMENTS(order)];
	GtkWidget *loop_w[G_N_ELEMENTS(loop)];

	/* Build the deadbeef-style widget source: a menubar with one submenu
	 * holding two independent shared GtkRadioMenuItem groups. */
	GtkWidget *bar     = gtk_menu_bar_new();
	GtkWidget *top     = gtk_menu_item_new_with_mnemonic("Playback");
	GtkWidget *menu    = gtk_menu_new();
	gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), menu);
	gtk_menu_shell_append(GTK_MENU_SHELL(bar), top);

	append_group(menu, order, G_N_ELEMENTS(order), order_w);
	append_group(menu, loop, G_N_ELEMENTS(loop), loop_w);

	gtk_widget_show_all(bar);

	unity_gtk_menu_shell_set_debug(FALSE);
	unity_gtk_action_group_set_debug(FALSE);

	UnityGtkMenuShell   *shell         = unity_gtk_menu_shell_new(bar);
	UnityGtkActionGroup *action_group  = unity_gtk_action_group_new(NULL);
	unity_gtk_action_group_connect_shell(action_group, shell);

	/* Export the parser view over the bus so we can observe real traffic. */
	g_autofree char *bus_name = g_strdup_printf(
	    "org.ValaPanel.Test.RadioFrozen%u", g_random_int_range(10000, 99999));
	g_autofree char *obj_path = g_strdup_printf(
	    "/org/ValaPanel/Test/RadioFrozen%u", g_random_int_range(10000, 99999));

	DBusMenuExporter *exporter = dbus_menu_exporter_new(G_MENU_MODEL(shell),
	                                                    "unity",
	                                                    G_ACTION_GROUP(action_group),
	                                                    bus_name,
	                                                    obj_path);

	g_autoptr(GDBusConnection) conn = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
	g_assert_nonnull(conn);
	wire_tap_subscribe(conn, bus_name, obj_path);

	/* Let the exporter settle on the initial snapshot (the 200 ms flush). */
	settle(600);

	int failures = 0;

	/* Drive the radios purely via set_active() and require the wire to
	 * follow. The sequences deliberately return to the initially-active
	 * member ("Linear" / "Loop all") mid-run: a frozen wire emits nothing
	 * for that switch either, because that member was never tracked off. */
	static const int order_seq[] = { 1, 2, 3, 0, 2 };
	static const int loop_seq[]  = { 1, 2, 0 };

	for (guint s = 0; s < G_N_ELEMENTS(order_seq); s++)
	{
		int updates = switch_radio(order_w[order_seq[s]]);
		g_assert_cmpint(updates, >, 0); /* fails here on a frozen wire */
		if (updates == 0)
			failures++;
	}

	for (guint s = 0; s < G_N_ELEMENTS(loop_seq); s++)
	{
		int updates = switch_radio(loop_w[loop_seq[s]]);
		g_assert_cmpint(updates, >, 0);
		if (updates == 0)
			failures++;
	}

	g_assert_cmpint(failures, ==, 0);

	wire_tap_unsubscribe(conn);
	/* This test (unlike the client-side E2E tests) exports a bus name and
	 * subscribes on the shared G_BUS_TYPE_SESSION singleton. Unsubscribe and
	 * drop our refs in a clean order so GDBus does not fire a watched-bus-name
	 * weak notify on a still-referenced object at process shutdown. */
	g_object_unref(exporter);
	settle(200);
	g_object_unref(G_MENU_MODEL(shell));
	g_object_unref(action_group);
	gtk_widget_destroy(bar);
	settle(200);
}

#else /* GTK4 has no GtkRadioMenuItem to drive this way. */

void test_func(void)
{
	/* Intentionally a no-op under GTK4. */
}

#endif
