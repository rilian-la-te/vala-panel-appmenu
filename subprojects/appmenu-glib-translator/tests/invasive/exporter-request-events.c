/* SPDX-License-Identifier: LGPL-3.0-or-later */

/* Drives the real exporter over D-Bus the way a panel does, with no importer
 * anywhere on the path.
 *
 * The model holds two submenus (each carries a submenu-action, so the exporter
 * only opens them on request) and two leaf items (each carries an action). The
 * scenario then:
 *   1. reads the whole layout with GetLayout(0, -1) and learns every item id
 *      from it, checking that all four of our items showed up;
 *   2. calls AboutToShowGroup with the two submenu ids and observes that the
 *      exporter drove each submenu-action to TRUE and keeps it TRUE;
 *   3. calls EventGroup with one clicked event per leaf id and observes that
 *      each source action was activated exactly once;
 *   4. re-reads the subtree of each submenu, which is what a panel does after
 *      AboutToShowGroup, and observes that both branches are still published as
 *      open submenus afterwards.
 *
 * Ids are discovered rather than chosen: the exporter hands them out in the
 * order its tracker adds the items, so the layout is the only place they can
 * come from. */

#include "comparator.h"
#include "definitions.h"
#include "exporter/exporter.h"
#include "invasive-fixture.h"

static const char *const SUBMENU_LABELS[]  = { "FileGroup", "RecentGroup" };
static const char *const LEAF_LABELS[]     = { "LeafOne", "LeafTwo" };

/* The exporter is built with the "app" action prefix, so it looks every model
 * action up on the muxer as "app.<name>" and the muxer strips that prefix again
 * before reaching the group. Writing the names without a prefix here would ask
 * the muxer for a source it does not have, and the actions would never be
 * reached at all. */
static const char *const SUBMENU_ACTIONS[] = { "app.open-file-group", "app.open-recent-group" };
static const char *const LEAF_ACTIONS[]    = { "app.leaf-one", "app.leaf-two" };
static const char *const INSIDE_ACTIONS[]  = { "app.inside-group-0", "app.inside-group-1" };
/* ... while the group itself holds them bare, which is what GActionMap wants. */
static const char *const SUBMENU_NAMES[]   = { "open-file-group", "open-recent-group" };
static const char *const LEAF_NAMES[]      = { "leaf-one", "leaf-two" };

/* --- source-side actions -------------------------------------------------- */

/* One probe per source action. A submenu-action that ever reports FALSE would
 * mean the AboutToShowGroup request never reached it, and a leaf-action counts
 * its activations so a clicked event that is dropped - or delivered twice - is
 * caught. */
typedef struct
{
	GSimpleAction *action;
	int true_states;
	int false_states;
	int activations;
} ActionProbe;

/* The exporter keeps firing change-state at the action while it tears down, so
 * unhook every handler before the probes they write to are freed. */
static void forget_probes(ActionProbe **probes, int n_probes)
{
	for (int i = 0; i < n_probes; i++)
		g_signal_handlers_disconnect_matched(probes[i]->action, G_SIGNAL_MATCH_DATA,
		                                     0, 0, NULL, NULL, NULL);
}

static void record_state(GSimpleAction *action, GVariant *state, ActionProbe *probe)
{
	(void)action;
	if (!g_variant_is_of_type(state, G_VARIANT_TYPE_BOOLEAN))
		return;
	if (g_variant_get_boolean(state))
		probe->true_states++;
	else
		probe->false_states++;
}

static void record_activation(GSimpleAction *action, GVariant *parameter, ActionProbe *probe)
{
	(void)action;
	(void)parameter;
	probe->activations++;
}

static ActionProbe *add_submenu_action(GSimpleActionGroup *group, const char *name)
{
	ActionProbe *probe    = g_new0(ActionProbe, 1);
	GSimpleAction *action = g_simple_action_new_stateful(name,
	                                                     G_VARIANT_TYPE_BOOLEAN,
	                                                     g_variant_new_boolean(FALSE));

	g_signal_connect(action, "change-state", G_CALLBACK(record_state), probe);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(action));
	probe->action = action;
	g_object_unref(action);

	return probe;
}

static ActionProbe *add_leaf_action(GSimpleActionGroup *group, const char *name)
{
	ActionProbe *probe    = g_new0(ActionProbe, 1);
	GSimpleAction *action = g_simple_action_new(name, NULL);

	g_signal_connect(action, "activate", G_CALLBACK(record_activation), probe);
	g_action_map_add_action(G_ACTION_MAP(group), G_ACTION(action));
	probe->action = action;
	g_object_unref(action);

	return probe;
}

/* --- the model ------------------------------------------------------------ */

/* One section holding both submenus (each with a submenu-action) and both leaf
 * items (each with an action). The submenus hold one item each: they have to be
 * real submenus for the exporter to publish children-display=submenu, but their
 * contents are not what is under test. */
static GMenu *build_menu(GSimpleActionGroup *group, ActionProbe *submenu_probes[2],
                         ActionProbe *leaf_probes[2])
{
	GMenu *section = g_menu_new();

	for (int i = 0; i < 2; i++)
	{
		submenu_probes[i] = add_submenu_action(group, SUBMENU_NAMES[i]);

		GMenu *sub        = g_menu_new();
		g_menu_append(sub, "Inside", INSIDE_ACTIONS[i]);
		GMenuItem *branch = g_menu_item_new_submenu(SUBMENU_LABELS[i], G_MENU_MODEL(sub));
		g_menu_item_set_attribute(branch,
		                          G_MENU_ATTRIBUTE_SUBMENU_ACTION,
		                          "s",
		                          SUBMENU_ACTIONS[i]);
		g_menu_append_item(section, branch);
		g_object_unref(branch);
		g_object_unref(sub);
	}

	for (int i = 0; i < 2; i++)
	{
		leaf_probes[i] = add_leaf_action(group, LEAF_NAMES[i]);

		GMenuItem *leaf = g_menu_item_new(LEAF_LABELS[i], LEAF_ACTIONS[i]);
		g_menu_append_item(section, leaf);
		g_object_unref(leaf);
	}

	GMenu *root = g_menu_new();
	g_menu_append_section(root, NULL, G_MENU_MODEL(section));
	g_object_unref(section);

	return root;
}

/* --- bus plumbing --------------------------------------------------------- */

static GDBusConnection *bus_connection(void)
{
	GError *error               = NULL;
	GDBusConnection *connection = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);
	g_assert_no_error(error);
	g_assert_nonnull(connection);
	return connection;
}

/* Everything below calls the exporter over the bus. Because the exporter lives
 * in this very process, a blocking *_sync call would have to be answered by our
 * own client-side connection - which the calling thread can no longer pump - and
 * would time out. So every call is async and the reply is waited for by running
 * the default main context, exactly like the importer and mock-server tests do. */
typedef struct
{
	GMainLoop *loop;
	GVariant  *reply;
	GError    *error;
} BusCall;

static void bus_call_ready(GObject *source_object, GAsyncResult *result, gpointer user_data)
{
	(void) source_object;
	BusCall *call = user_data;

	call->reply = g_dbus_connection_call_finish(G_DBUS_CONNECTION(source_object),
	                                            result,
	                                            &call->error);
	g_main_loop_quit(call->loop);
}

/* Issues a call and pumps the main loop until it is answered. Returns the reply
 * (caller owns it) and fails the test on any error. Takes ownership of @params:
 * it is sunk (so a floating builder result is claimed, not leaked) and dropped
 * once the call has been issued. */
static GVariant *bus_call(GDBusConnection *connection, const char *method, GVariant *params,
                          const GVariantType *reply_type)
{
	BusCall call = { .loop = g_main_loop_new(NULL, FALSE) };
	g_variant_ref_sink(params);

	g_dbus_connection_call(connection,
	                       TEST_BUS_NAME,
	                       TEST_OBJECT_PATH,
	                       "com.canonical.dbusmenu",
	                       method,
	                       params,
	                       reply_type,
	                       G_DBUS_CALL_FLAGS_NONE,
	                       10000,
	                       NULL,
	                       bus_call_ready,
	                       &call);
	g_main_loop_run(call.loop);
	g_main_loop_unref(call.loop);

	g_variant_unref(params);

	if (call.error != NULL)
	{
		g_printerr("%s failed: %s\n", method, call.error->message);
		g_clear_error(&call.error);
	}
	g_assert_nonnull(call.reply);

	return call.reply;
}

/* GetLayout(parentId, recursionDepth, propertyNames) -> (u revision, (ia{sv}av) layout).
 * Returns the layout, which the caller owns. */
static GVariant *get_layout(GDBusConnection *connection, gint parent_id, gint recursion_depth)
{
	g_autoptr(GVariant) reply = bus_call(connection,
	                                     "GetLayout",
	                                     g_variant_new("(ii@as)",
	                                                   parent_id,
	                                                   recursion_depth,
	                                                   g_variant_new_strv(NULL, 0)),
	                                     G_VARIANT_TYPE("(u(ia{sv}av))"));
	return g_variant_get_child_value(reply, 1);
}

/* AboutToShowGroup(ai ids) -> (ai updatesNeeded, ai idErrors).
 * Fails the test when the server rejected an id and returns how many ids it
 * answered as needing an update. @who only names the call in the failure text. */
static guint about_to_show_group(GDBusConnection *connection, GVariant *ids, const char *who)
{
	g_autoptr(GVariant) reply = bus_call(connection,
	                                     "AboutToShowGroup",
	                                     g_variant_new("(@ai)", ids),
	                                     G_VARIANT_TYPE("(aiai)"));

	g_autoptr(GVariant) updates   = g_variant_get_child_value(reply, 0);
	g_autoptr(GVariant) id_errors = g_variant_get_child_value(reply, 1);
	guint n_errors                = g_variant_n_children(id_errors);
	guint n_updates               = g_variant_n_children(updates);

	if (n_errors > 0)
	{
		gint32 bad = -1;
		g_variant_get_child(id_errors, 0, "i", &bad);
		g_printerr("%s rejected %u id(s), first is %d\n", who, n_errors, bad);
	}

	g_assert_cmpuint(n_errors, ==, 0);
	return n_updates;
}

/* EventGroup(a(isvu) events) -> (ai idErrors). Must accept every event. */
static void event_group(GDBusConnection *connection, GVariant *events)
{
	g_autoptr(GVariant) reply = bus_call(connection,
	                                     "EventGroup",
	                                     g_variant_new("(@a(isvu))", events),
	                                     G_VARIANT_TYPE("(ai)"));

	g_autoptr(GVariant) id_errors = g_variant_get_child_value(reply, 0);
	guint n_errors                = g_variant_n_children(id_errors);
	if (n_errors > 0)
	{
		gint32 bad = -1;
		g_variant_get_child(id_errors, 0, "i", &bad);
		g_printerr("EventGroup rejected %u id(s), first is %d\n", n_errors, bad);
	}

	g_assert_cmpuint(n_errors, ==, 0);
}

/* --- layout reading ------------------------------------------------------- */

/* Depth-first walk of a (ia{sv}av) subtree that records the id of every item
 * whose label is one of ours. Ids are stored offset by one so that id 0 cannot
 * be confused with "not found" in the hash table. */
static void collect_ids(GVariant *item, GHashTable *wanted, GHashTable *ids)
{
	gint32 id = -1;
	g_autoptr(GVariant) props    = NULL;
	g_autoptr(GVariant) children = NULL;

	g_variant_get(item, "(i@a{sv}@av)", &id, &props, &children);

	g_autofree char *label = NULL;
	if (g_variant_lookup(props, DBUS_MENU_PROP_LABEL, "s", &label) &&
	    g_hash_table_contains(wanted, label))
		g_hash_table_replace(ids, g_strdup(label), GINT_TO_POINTER(id + 1));

	GVariantIter iter;
	g_variant_iter_init(&iter, children);
	GVariant *child;
	while ((child = g_variant_iter_next_value(&iter)))
	{
		g_autoptr(GVariant) sub = g_variant_get_variant(child);
		collect_ids(sub, wanted, ids);
		g_variant_unref(child);
	}
}

static gint id_of(GHashTable *ids, const char *label, GString *errors)
{
	gpointer value = g_hash_table_lookup(ids, label);
	if (value == NULL)
	{
		g_string_append_printf(errors, "the layout holds no item labelled '%s'\n", label);
		return -1;
	}
	return GPOINTER_TO_INT(value) - 1;
}

/* Whether a (ia{sv}av) subtree carries children-display. */
static gboolean subtree_is_submenu(GVariant *item)
{
	g_autoptr(GVariant) props = g_variant_get_child_value(item, 1);
	g_autofree char *display  = NULL;

	if (!g_variant_lookup(props, DBUS_MENU_PROP_CHILDREN_DISPLAY, "s", &display))
		return FALSE;
	return g_str_equal(display, DBUS_MENU_CHILDREN_DISPLAY_SUBMENU);
}

/* --- the scenario --------------------------------------------------------- */

static void scenario_exporter_request_events(GString *errors)
{
	GSimpleActionGroup *group = g_simple_action_group_new();
	ActionProbe *submenu_probes[2];
	ActionProbe *leaf_probes[2];

	GMenu *root = build_menu(group, submenu_probes, leaf_probes);

	/* --- 1. Export the model. --- */
	DBusMenuExporter *exporter = dbus_menu_exporter_new(G_MENU_MODEL(root),
	                                                    "app",
	                                                    G_ACTION_GROUP(group),
	                                                    TEST_BUS_NAME,
	                                                    TEST_OBJECT_PATH);
	test_wait();

	g_autoptr(GDBusConnection) connection = bus_connection();

	/* --- 2. GetLayout(0, -1): the whole tree, so every id is visible at once. --- */
	g_autoptr(GVariant) layout = get_layout(connection, 0, -1);

	GHashTable *wanted = g_hash_table_new(g_str_hash, g_str_equal);
	GHashTable *ids    = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	for (int i = 0; i < 2; i++)
	{
		g_hash_table_add(wanted, (gpointer) SUBMENU_LABELS[i]);
		g_hash_table_add(wanted, (gpointer) LEAF_LABELS[i]);
	}
	collect_ids(layout, wanted, ids);

	if (g_hash_table_size(ids) != 4)
		g_string_append_printf(errors,
		                       "GetLayout: found %u of our 4 items, expected 4\n",
		                       g_hash_table_size(ids));

	gint submenu_ids[2] = { -1, -1 };
	gint leaf_ids[2]    = { -1, -1 };
	for (int i = 0; i < 2; i++)
	{
		submenu_ids[i] = id_of(ids, SUBMENU_LABELS[i], errors);
		leaf_ids[i]    = id_of(ids, LEAF_LABELS[i], errors);
	}

	/* Nothing has been requested yet, so no submenu-action may have been opened. */
	for (int i = 0; i < 2; i++)
	{
		if (submenu_probes[i]->true_states != 0)
			g_string_append_printf(errors,
			                       "%s: submenu-action was opened %d time(s) before "
			                       "AboutToShowGroup\n",
			                       SUBMENU_ACTIONS[i],
			                       submenu_probes[i]->true_states);
	}

	if (errors->len > 0)
		goto out;

	/* --- 3. AboutToShowGroup on the two submenu ids: both actions must go TRUE. --- */
	GVariantBuilder builder;

	g_variant_builder_init(&builder, G_VARIANT_TYPE("ai"));
	for (int i = 0; i < 2; i++)
		g_variant_builder_add(&builder, "i", submenu_ids[i]);

	/* The builder hands back a floating variant that bus_call() sinks and frees;
	 * hand it straight over without an extra reference. */
	guint n_updates = about_to_show_group(connection, g_variant_builder_end(&builder),
	                                      "AboutToShowGroup(submenus)");
	if (n_updates != 2)
		g_string_append_printf(errors,
		                       "AboutToShowGroup answered %u updates for 2 submenu ids\n",
		                       n_updates);

	/* The state change reaches the action through the action tree, so let the
	 * round-trip settle before reading what the probes recorded. */
	test_wait();

	for (int i = 0; i < 2; i++)
	{
		if (submenu_probes[i]->true_states < 1)
			g_string_append_printf(errors,
			                       "%s: AboutToShowGroup never set the submenu-action "
			                       "TRUE\n",
			                       SUBMENU_ACTIONS[i]);
		if (submenu_probes[i]->false_states != 0)
			g_string_append_printf(errors,
			                       "%s: submenu-action went FALSE %d time(s) while the "
			                       "submenu should stay open\n",
			                       SUBMENU_ACTIONS[i],
			                       submenu_probes[i]->false_states);
	}

	/* --- 4. EventGroup with one clicked event per leaf item. --- */
	g_variant_builder_init(&builder, G_VARIANT_TYPE("a(isvu)"));
	for (int i = 0; i < 2; i++)
		g_variant_builder_add(&builder,
		                      "(isvu)",
		                      leaf_ids[i],
		                      DBUS_MENU_EVENT_ACTIVATED,
		                      g_variant_new("v", g_variant_new_int32(0)),
		                      (guint32) CURRENT_TIME);
	event_group(connection, g_variant_builder_end(&builder));

	test_wait();

	for (int i = 0; i < 2; i++)
	{
		if (leaf_probes[i]->activations != 1)
			g_string_append_printf(errors,
			                       "%s: clicked event activated it %d time(s), expected "
			                       "exactly once\n",
			                       LEAF_ACTIONS[i],
			                       leaf_probes[i]->activations);
	}

	/* --- 5. A panel re-reads a submenu it was told to open. Both branches must
	 * still be published as submenus: the leaf clicks must not have closed them. --- */
	for (int i = 0; i < 2; i++)
	{
		g_autoptr(GVariant) subtree = get_layout(connection, submenu_ids[i], -1);
		if (!subtree_is_submenu(subtree))
			g_string_append_printf(errors,
			                       "%s: after the leaf clicks GetLayout(%d) no longer "
			                       "reports children-display=submenu\n",
			                       SUBMENU_LABELS[i],
			                       submenu_ids[i]);
	}

	for (int i = 0; i < 2; i++)
	{
		if (submenu_probes[i]->false_states != 0)
			g_string_append_printf(errors,
			                       "%s: re-reading the submenu closed the action (%d "
			                       "FALSE state(s))\n",
			                       SUBMENU_ACTIONS[i],
			                       submenu_probes[i]->false_states);
	}

out:
	g_hash_table_destroy(ids);
	g_hash_table_destroy(wanted);

	/* The exporter drives the action group while it dies, so it must be gone
	 * before the probes it was reporting to are freed. */
	g_object_unref(exporter);
	test_wait();

	forget_probes(submenu_probes, 2);
	forget_probes(leaf_probes, 2);

	g_object_unref(group);
	g_object_unref(root);

	for (int i = 0; i < 2; i++)
	{
		g_free(submenu_probes[i]);
		g_free(leaf_probes[i]);
	}
}

G_GNUC_INTERNAL void test_func(void)
{
	invasive_scenario_run(scenario_exporter_request_events);
}
