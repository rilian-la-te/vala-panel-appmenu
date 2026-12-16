/* SPDX-License-Identifier: LGPL-3.0-or-later */
#include "test-helper.h"

const char *test_path = "/e2e/radio/importer-source";

void test_func(void)
{
	E2E e;
	e2e_setup(&e);

	char *small_act = imported_action_for_label(e.imported_model, "Small");
	char *large_act = imported_action_for_label(e.imported_model, "Large");
	CHECK(&e, "radio/i2s/found-small", small_act != NULL);
	CHECK(&e, "radio/i2s/found-large", large_act != NULL);
	if (!small_act || !large_act)
	{
		g_free(small_act);
		g_free(large_act);
		e2e_teardown(&e);
		return;
	}

	CHECK(&e,
	      "radio/i2s/initial-large-unselected",
	      radio_state_is(e.imported_actions, large_act, DBUS_MENU_ACTION_RADIO_UNSELECTED));
	CHECK(&e,
	      "radio/i2s/initial-small-selected",
	      radio_state_is(e.imported_actions, small_act, DBUS_MENU_ACTION_RADIO_SELECTED));

	g_action_group_activate_action(e.imported_actions,
	                               large_act,
	                               g_variant_new_string(DBUS_MENU_ACTION_RADIO_SELECTED));
	settle(300);

	/* 1) source переключился на large */
	GVariant *st = g_action_group_get_action_state(G_ACTION_GROUP(e.actions), "size");
	CHECK(&e,
	      "radio/i2s/src-large",
	      st && g_strcmp0(g_variant_get_string(st, NULL), "large") == 0);
	if (st)
		g_variant_unref(st);

	/* 2) roundtrip: Large стал selected, Small — unselected */
	CHECK(&e,
	      "radio/i2s/after-large-selected",
	      radio_state_is(e.imported_actions, large_act, DBUS_MENU_ACTION_RADIO_SELECTED));
	CHECK(&e,
	      "radio/i2s/after-small-unselected",
	      radio_state_is(e.imported_actions, small_act, DBUS_MENU_ACTION_RADIO_UNSELECTED));

	/* 3) the untouched member must keep reporting its own "-"; a change on
	 * one member must not produce a second "" event */
	CHECK(&e,
	      "radio/i2s/stay-large-selected",
	      radio_state_is(e.imported_actions, large_act, DBUS_MENU_ACTION_RADIO_SELECTED));
	CHECK(&e,
	      "radio/i2s/stay-small-unselected",
	      radio_state_is(e.imported_actions, small_act, DBUS_MENU_ACTION_RADIO_UNSELECTED));

	/* 4) drive the radio back from the *source* side and check both members
	 * again: Small becomes "+" and Large must follow to "-" even though it
	 * was never activated from the imported side. */
	g_action_group_activate_action(G_ACTION_GROUP(e.actions),
	                               "size",
	                               g_variant_new_string("small"));
	settle(300);

	GVariant *back = g_action_group_get_action_state(G_ACTION_GROUP(e.actions), "size");
	CHECK(&e,
	      "radio/i2s/src-small",
	      back && g_strcmp0(g_variant_get_string(back, NULL), "small") == 0);
	if (back)
		g_variant_unref(back);

	CHECK(&e,
	      "radio/i2s/back-small-selected",
	      radio_state_is(e.imported_actions, small_act, DBUS_MENU_ACTION_RADIO_SELECTED));
	CHECK(&e,
	      "radio/i2s/back-large-unselected",
	      radio_state_is(e.imported_actions, large_act, DBUS_MENU_ACTION_RADIO_UNSELECTED));

	g_free(small_act);
	g_free(large_act);
	e2e_teardown(&e);
}
