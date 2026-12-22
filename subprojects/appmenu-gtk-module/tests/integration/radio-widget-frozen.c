/* SPDX-License-Identifier: LGPL-3.0-or-later */
/*
 * radio-widget-frozen: reproduce the deadbeef "two radio items active at
 * once" mechanism end-to-end.
 *
 * The mechanism this test protects against is a *frozen* radio group: the
 * exporter keeps reporting the initially-active member as selected after the
 * application has moved the selection somewhere else, so the panel ends up
 * showing two active items.
 *
 * The source of the selection differs per GTK major version, because that is
 * the only place the two scanners can be equivalent:
 *
 * GTK3: deadbeef drives shared GtkRadioMenuItems through
 * gtk_check_menu_item_set_active() with no GAction behind them. A GtkRadioMenuItem
 * emits no "notify::active" for programmatic switches, so a parser that
 * refreshes exported toggle-state only from that notify is deaf to them and the
 * wire freezes. This variant builds that exact widget configuration (two
 * independent shared radio groups) and drives it through the real
 * parser -> exporter pipeline.
 *
 * GTK4: there is no widget-side menu scanner at all. The scanner here is
 * GtkPopoverMenu-driven: every radio group becomes one monitor-model submenu
 * whose GtkModelButtons carry a base64-encoded detailed action as their "text"
 * (see the UnityGtkActionGroup docs), the selection lives in the real GAction
 * state, and GtkPopoverMenu mirrors that state onto the buttons' "active".
 * The equivalent of deadbeef's set_active() is therefore an application-driven
 * change-state() on the real action. This variant drives every selection
 * through that path and watches the wire for a com.canonical.dbusmenu
 * ItemsPropertiesUpdated (toggle-state) batch per switch, plus the state the
 * importer reads back afterwards.
 *
 * Known GTK4 scanner defect (why this variant fails): the GTK4 scanner refreshes
 * a radio group's exported toggle-state solely from GtkModelButton::active (see
 * unity_gtk_action_widget_notify in src/gtk-4.0/appmenu-gtk-action-group.c), but
 * it only ever connects that notify handler to ONE button of the group at a time:
 * unity_gtk_action_connect_widgets() hooks the main button (the member that
 * matches the group's *current* self->state), and the only other button ever
 * hooked is the one connect_button() reaches via a single g_idle_add_once for
 * the last-registered pending_state. In a radio group with more than the two
 * incidentally-tracked members, the rest of the members have no notify handler
 * at all. So an application-driven change-state() that moves the selection onto
 * a never-hooked member (Shuffle / Random here) flips that button's "active" but
 * nobody is listening: no action_state_changed fires, and the wire stays frozen
 * on the initially-active member -- exactly the deadbeef mechanism, and how two
 * members can read as active. Note this is independent of realize/map (the
 * buttons do move "active" here); it is a coverage bug in which buttons the
 * scanner observes. The fix belongs in the GTK4 scanner: observe every member
 * button's "active" (or the group's real action state) rather than just the one
 * currently-selected widget, the way the GTK3 scanner hooks each radio member's
 * GtkRadioMenuItem::activate.
 */
#include "test-helper.h"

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

#if GTK_MAJOR_VERSION == 3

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

#else /* GTK4: no GtkRadioMenuItem; drive the equivalent state change. */

static const char *const order_labels[] = { "Linear", "Shuffle", "Random", "Albums" };
static const char *const loop_labels[]  = { "Loop all", "Repeat one", "No repeat" };

static GSimpleActionGroup *app_actions;
static GtkWidget          *source_widget;

/* One member of a radio group: its label, its action target and the action name
 * as the *imported* model exposes it (the dbusmenu importer synthesises "id-N"). */
typedef struct
{
	const char *label;
	const char *target;
	char       *imported_action;
} Member;

static void
radio_change_state(GSimpleAction *a, GVariant *v, gpointer u)
{
	(void)u;
	g_simple_action_set_state(a, v);
}

/* The application-side radio action behind one group, as the app declares it. */
static void
add_radio_action(const char *name, const char *initial)
{
	GSimpleAction *a =
	    g_simple_action_new_stateful(name, G_VARIANT_TYPE_STRING, g_variant_new_string(initial));
	g_signal_connect(a, "change-state", G_CALLBACK(radio_change_state), NULL);
	g_action_map_add_action(G_ACTION_MAP(app_actions), G_ACTION(a));
	g_object_unref(a);
}

static void
append_group(GMenu *menu, const char *action, const char *const *labels, guint n)
{
	for (guint i = 0; i < n; i++)
	{
		GMenuItem *it = g_menu_item_new(labels[i], action);
		g_menu_item_set_attribute(it, G_MENU_ATTRIBUTE_TARGET, "s", labels[i]);
		g_menu_append_item(menu, it);
		g_object_unref(it);
	}
}

/* Resolve the action name the importer synthesised for each radio member.
 *
 * The wire carries no source action name (the exporter renames every item and
 * the importer re-synthesises an "ord-<ptr>-i-N" action per item), and every
 * member shares one detailed action on the source side, so neither an
 * action-name nor a name->action lookup can tell the members apart. Match each
 * member by its label instead, which the exporter forwards unchanged. */
typedef struct
{
	Member *members;
	guint   n;
	guint   resolved;
} GroupWalk;

static void
collect_actions(GMenuModel *m, GroupWalk *walk)
{
	int count = g_menu_model_get_n_items(m);
	for (int i = 0; i < count; i++)
	{
		g_autofree char *label = NULL;
		g_menu_model_get_item_attribute(m, i, G_MENU_ATTRIBUTE_LABEL, "s", &label);

		for (guint k = 0; label && k < walk->n; k++)
		{
			if (walk->members[k].imported_action ||
			    g_strcmp0(label, walk->members[k].label) != 0)
				continue;
			g_menu_model_get_item_attribute(m,
			                                i,
			                                G_MENU_ATTRIBUTE_ACTION,
			                                "s",
			                                &walk->members[k].imported_action);
			if (walk->members[k].imported_action)
			{
				const char *dot = strrchr(walk->members[k].imported_action, '.');
				if (dot)
				{
					char *short_name = g_strdup(dot + 1);
					g_free(walk->members[k].imported_action);
					walk->members[k].imported_action = short_name;
				}
				walk->resolved++;
			}
			break;
		}

		GMenuModel *sub = g_menu_model_get_item_link(m, i, G_MENU_LINK_SUBMENU);
		if (sub)
		{
			collect_actions(sub, walk);
			g_object_unref(sub);
		}
		GMenuModel *sec = g_menu_model_get_item_link(m, i, G_MENU_LINK_SECTION);
		if (sec)
		{
			collect_actions(sec, walk);
			g_object_unref(sec);
		}
	}
}

/* The application selects @target in @action, exactly the way deadbeef selects a
 * radio member: from the application side, without any panel interaction. Report
 * how many ItemsPropertiesUpdated batches the exporter emitted while settling; a
 * frozen scanner emits none. */
static int
choose_member(const char *action, const char *target)
{
	int before = wire_tap_count();
	g_action_group_change_action_state(G_ACTION_GROUP(app_actions),
	                                   action,
	                                   g_variant_new_string(target));
	settle(400);
	return wire_tap_count() - before;
}

/* Walk the imported action group and report how many members of one radio group
 * the panel currently sees as selected ("+"). More than one is the "two radio
 * items active at once" symptom; zero is the frozen-group symptom. */
static guint
count_selected(GActionGroup *g, Member *members, guint n)
{
	guint selected = 0;
	for (guint i = 0; i < n; i++)
		if (members[i].imported_action &&
		    radio_state_is(g, members[i].imported_action, DBUS_MENU_ACTION_RADIO_SELECTED))
			selected++;
	return selected;
}

static gboolean
member_selected(GActionGroup *g, Member *members, guint n, const char *target)
{
	for (guint i = 0; i < n; i++)
	{
		if (g_strcmp0(members[i].target, target) != 0)
			continue;
		return members[i].imported_action != NULL &&
		       radio_state_is(g,
		                      members[i].imported_action,
		                      DBUS_MENU_ACTION_RADIO_SELECTED);
	}
	return FALSE;
}

void test_func(void)
{
	/* Source model: the two radio groups, as an app with real GActions declares
	 * them. This is the GTK4 equivalent of deadbeef's shared radio groups. */
	GMenu *root = g_menu_new();
	GMenu *menu = g_menu_new();
	append_group(menu, "app.order", order_labels, G_N_ELEMENTS(order_labels));
	append_group(menu, "app.loop", loop_labels, G_N_ELEMENTS(loop_labels));
	g_menu_append_section(root, NULL, G_MENU_MODEL(menu));
	g_object_unref(menu);

	app_actions = g_simple_action_group_new();
	add_radio_action("order", order_labels[0]);
	add_radio_action("loop", loop_labels[0]);

	/* The widget the real GTK4 scanner runs on: GtkPopoverMenu builds the
	 * GtkModelButton tree the scanner probes, and mirrors the radio state onto it. */
	source_widget = g_object_ref_sink(gtk_popover_menu_new_from_model(G_MENU_MODEL(root)));
	gtk_widget_insert_action_group(source_widget, "app", G_ACTION_GROUP(app_actions));

	UnityGtkActionGroup *action_group = unity_gtk_action_group_new(source_widget);
	UnityGtkMenuShell   *shell        = unity_gtk_menu_shell_new(action_group, G_MENU_MODEL(root));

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

	/* Let the scanner settle and the exporter flush its initial snapshot. */
	settle(600);

	/* Import the wire so we can also assert the state the panel reads, not just
	 * that something was sent. */
	DBusMenuImporter *importer = dbus_menu_importer_new(bus_name, obj_path);
	settle(400);
	g_autoptr(GMenuModel) imported_model = NULL;
	GActionGroup         *imported_actions = NULL;
	g_object_get(importer, "model", &imported_model, "action-group", &imported_actions, NULL);
	g_assert_nonnull(imported_model);
	g_assert_nonnull(imported_actions);
	settle(200);

	Member order_m[G_N_ELEMENTS(order_labels)] = { 0 };
	Member loop_m[G_N_ELEMENTS(loop_labels)]   = { 0 };
	for (guint i = 0; i < G_N_ELEMENTS(order_labels); i++)
	{
		order_m[i].label  = order_labels[i];
		order_m[i].target = order_labels[i];
	}
	for (guint i = 0; i < G_N_ELEMENTS(loop_labels); i++)
	{
		loop_m[i].label  = loop_labels[i];
		loop_m[i].target = loop_labels[i];
	}
	/* The importer exposes each member under its own synthesised name, so resolve
	 * them by label. */
	{
		GroupWalk order_walk = { order_m, G_N_ELEMENTS(order_m), 0 };
		GroupWalk loop_walk  = { loop_m, G_N_ELEMENTS(loop_m), 0 };
		collect_actions(imported_model, &order_walk);
		collect_actions(imported_model, &loop_walk);
		g_assert_cmpuint(order_walk.resolved, == , G_N_ELEMENTS(order_m));
		g_assert_cmpuint(loop_walk.resolved, == , G_N_ELEMENTS(loop_m));
	}

	for (guint i = 0; i < G_N_ELEMENTS(order_m); i++)
		g_assert_nonnull(order_m[i].imported_action);
	for (guint i = 0; i < G_N_ELEMENTS(loop_m); i++)
		g_assert_nonnull(loop_m[i].imported_action);

	/* The scanner must expose the selection from the start: exactly the
	 * initially-active member reported as selected. */
	g_assert_cmpuint(count_selected(imported_actions, order_m, G_N_ELEMENTS(order_m)), == , 1);
	g_assert_true(member_selected(imported_actions,
	                              order_m,
	                              G_N_ELEMENTS(order_m),
	                              order_labels[0]));

	/* The sequences deliberately return to the initially-active member mid-run:
	 * a frozen wire emits nothing for that switch either, because that member was
	 * never tracked off. */
	static const int order_seq[] = { 1, 2, 3, 0 };
	static const int loop_seq[]  = { 1, 2, 0 };

	int failures = 0;

	for (guint s = 0; s < G_N_ELEMENTS(order_seq); s++)
	{
		const char *target = order_labels[order_seq[s]];
		int updates        = choose_member("order", target);

		if (updates == 0)
			g_printerr("radio/order: selection of '%s' produced no wire update\n", target);
		if (!member_selected(imported_actions, order_m, G_N_ELEMENTS(order_m), target))
			g_printerr("radio/order: panel does not show '%s' selected\n", target);
		if (count_selected(imported_actions, order_m, G_N_ELEMENTS(order_m)) != 1)
			g_printerr("radio/order: not exactly one member selected after '%s'\n", target);
		if (updates == 0 ||
		    !member_selected(imported_actions, order_m, G_N_ELEMENTS(order_m), target) ||
		    count_selected(imported_actions, order_m, G_N_ELEMENTS(order_m)) != 1)
			failures++;
	}

	for (guint s = 0; s < G_N_ELEMENTS(loop_seq); s++)
	{
		const char *target = loop_labels[loop_seq[s]];
		int updates        = choose_member("loop", target);

		if (updates == 0)
			g_printerr("radio/loop: selection of '%s' produced no wire update\n", target);
		if (!member_selected(imported_actions, loop_m, G_N_ELEMENTS(loop_m), target))
			g_printerr("radio/loop: panel does not show '%s' selected\n", target);
		if (count_selected(imported_actions, loop_m, G_N_ELEMENTS(loop_m)) != 1)
			g_printerr("radio/loop: not exactly one member selected after '%s'\n", target);
		if (updates == 0 ||
		    !member_selected(imported_actions, loop_m, G_N_ELEMENTS(loop_m), target) ||
		    count_selected(imported_actions, loop_m, G_N_ELEMENTS(loop_m)) != 1)
			failures++;
	}

	/* The two groups are independent: the wire must never show more than one
	 * member of either group active at the same time. */
	g_assert_cmpuint(count_selected(imported_actions, order_m, G_N_ELEMENTS(order_m)), == , 1);
	g_assert_cmpuint(count_selected(imported_actions, loop_m, G_N_ELEMENTS(loop_m)), == , 1);

	g_assert_cmpint(failures, ==, 0);

	for (guint i = 0; i < G_N_ELEMENTS(order_m); i++)
		g_free(order_m[i].imported_action);
	for (guint i = 0; i < G_N_ELEMENTS(loop_m); i++)
		g_free(loop_m[i].imported_action);

	wire_tap_unsubscribe(conn);
	/* This test (unlike the client-side E2E tests) exports a bus name and
	 * subscribes on the shared G_BUS_TYPE_SESSION singleton. Unsubscribe and
	 * drop our refs in a clean order so GDBus does not fire a watched-bus-name
	 * weak notify on a still-referenced object at process shutdown. */
	g_object_unref(importer);
	g_object_unref(imported_actions);
	settle(200);
	g_object_unref(exporter);
	settle(200);
	g_object_unref(G_MENU_MODEL(shell));
	g_object_unref(action_group);
	g_object_unref(source_widget);
	g_object_unref(app_actions);
	g_object_unref(root);
	settle(200);
}

#endif
