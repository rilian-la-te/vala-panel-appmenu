/* SPDX-License-Identifier: LGPL-3.0-or-later */


#include "comparator.h"
#include "invasive-fixture.h"

#define ICON_ATTRIBUTE G_MENU_ATTRIBUTE_ICON

/* One section with two items, the second of which owns a submenu. */
static GVariant *layout_with_submenu(const char *icon)
{
	GVariantBuilder layout;
	invasive_begin_root(&layout);

	invasive_begin_item(&layout, 10);
	invasive_add_string_prop(&layout, DBUS_MENU_PROP_ICON_NAME, icon);
	invasive_end_leaf_item(&layout);

	invasive_begin_item(&layout, 11);
	invasive_add_string_prop(&layout, DBUS_MENU_PROP_LABEL, "submenu item");
	invasive_add_string_prop(&layout, DBUS_MENU_PROP_ICON_NAME, icon);
	invasive_add_string_prop(&layout,
	                         DBUS_MENU_PROP_CHILDREN_DISPLAY,
	                         DBUS_MENU_CHILDREN_DISPLAY_SUBMENU);
	invasive_begin_children(&layout);
	invasive_add_label(&layout, 20, "child item");
	g_variant_builder_close(&layout); /* av of item 11 */
	g_variant_builder_close(&layout); /* (ia{sv}av) of item 11 */
	g_variant_builder_close(&layout); /* v of item 11 */

	invasive_end_root(&layout);
	return g_variant_builder_end(&layout);
}

static gboolean item_has_icon(GMenuModel *model, int index)
{
	g_autoptr(GVariant) icon = g_menu_model_get_item_attribute_value(model,
	                                                                index,
	                                                                ICON_ATTRIBUTE,
	                                                                NULL);
	return icon != NULL;
}

static void expect_icon(GString *errors, const char *who, GMenuModel *model, int index,
                        gboolean expected)
{
	gboolean got = model != NULL && item_has_icon(model, index);

	if (got != expected)
		g_string_append_printf(errors,
		                       "%s: item %d icon is %s, expected %s\n",
		                       who,
		                       index,
		                       got ? "present" : "absent",
		                       expected ? "present" : "absent");
}

static void scenario_icons(GString *errors)
{
	InvasiveFixture s = { 0 };
	invasive_scenario_start(&s, layout_with_submenu("edit-copy"), "org.valapanel.Icons");

	gboolean icons = FALSE;
	g_object_get(s.importer, "icons", &icons, NULL);
	if (icons)
		g_string_append_printf(errors, "importer: icons should default to FALSE\n");

	/* Icons on: the icon-name the server carries reaches the items. */
	g_object_set(s.importer, "icons", true, NULL);
	test_wait();

	/* Icons off: attributes are stripped from the whole tree. */
	g_object_set(s.importer, "icons", FALSE, NULL);
	test_wait();

	g_object_get(s.importer, "icons", &icons, NULL);
	if (icons)
		g_string_append_printf(errors, "importer: icons did not become FALSE\n");

	GMenuModel* section = invasive_section_model(s.target, 0);
	expect_icon(errors, "icons off: section", section, 0, FALSE);
	expect_icon(errors, "icons off: section", section, 1, FALSE);
	g_object_unref(section);

	/* Icons on: the icon-name the server carries reaches the items. */
	g_object_set(s.importer, "icons", true, NULL);
	test_wait();

	g_object_get(s.importer, "icons", &icons, NULL);
	if (!icons)
		g_string_append_printf(errors, "importer: icons did not become TRUE again\n");

	section = invasive_section_model(s.target, 0);
	expect_icon(errors, "icons off: section", section, 0, TRUE);
	expect_icon(errors, "icons off: section", section, 1, TRUE);
	g_object_unref(section);

	invasive_scenario_stop(&s);
}

G_GNUC_INTERNAL void test_func(void)
{
	invasive_scenario_run(scenario_icons);
}
