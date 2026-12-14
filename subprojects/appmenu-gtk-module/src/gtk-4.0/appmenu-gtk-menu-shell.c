/* SPDX-License-Identifier: LGPL-3.0-or-later */

/**
 * UnityGtkMenuShell:
 *
 * A #GMenuModel proxy over another #GMenuModel. It reports the same items,
 * attributes and links as its source, with two differences:
 *
 * - The "action" and "submenu-action" attributes carry the full action name (the item's
 *   own action plus every enclosing link's action-namespace, joined with "." exactly as GTK's
 *   menu tracker resolves it) with every dot from its last separator onward turned into "-",
 *   so a consumer still recognises the outer namespace while the detailed action is hyphenated:
 *   "unity.app.new" -> "unity.-app-new", "app.new" -> "-app-new".
 * - Every child model reached through a link is another proxy of this type, so the
 *   rewritten names reach the whole tree and no model owned by the source is ever handed
 *   out.
 */

#include "appmenu-gtk-menu-shell.h"
#include "appmenu-gtk-action-group.h"

/* Part of the menu model protocol but not exported by the installed headers. */
#ifndef G_MENU_ATTRIBUTE_SUBMENU_ACTION
#define G_MENU_ATTRIBUTE_SUBMENU_ACTION "submenu-action"
#endif

struct _UnityGtkMenuShell
{
	GMenuModel parent_instance;

	/*< private >*/
	UnityGtkActionGroup *group; /* owned */
	GMenuModel *source;         /* owned */
};

G_DEFINE_TYPE(UnityGtkMenuShell, unity_gtk_menu_shell, G_TYPE_MENU_MODEL)
G_GNUC_INTERNAL G_DEFINE_QUARK(unity_gtk_menu_shell, unity_gtk_menu_shell);

/* Returns a new reference. Every caller that wants a proxy for @source must go
 * through this factory, and the proxy holds @source strongly: handing the same
 * source model to two proxies would give one reference two owners. */
UnityGtkMenuShell *unity_gtk_menu_shell_new(UnityGtkActionGroup *group, GMenuModel *source)
{
	g_return_val_if_fail(UNITY_GTK_IS_ACTION_GROUP(group), NULL);
	g_return_val_if_fail(G_IS_MENU_MODEL(source), NULL);

	return g_object_new(unity_gtk_menu_shell_get_type(), "model", source,
	                    "action-group", group, NULL);
}

GMenuModel* unity_gtk_menu_shell_get_source(UnityGtkMenuShell* self)
{
	return self->source;
}

/* ------------------------------------------------------------------ *
 * GMenuModel vfuncs
 * ------------------------------------------------------------------ */

static gboolean model_is_mutable(GMenuModel *model)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(model);

	return !self->source || g_menu_model_is_mutable(self->source);
}

static gint model_get_n_items(GMenuModel *model)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(model);

	return self->source ? g_menu_model_get_n_items(self->source) : 0;
}

/* Only is_mutable / get_n_items / get_item_attributes / get_item_links are overridden. The
 * base class builds its iterator and single-value accessors on top of these two hash tables,
 * so those vfunc slots must be left untouched. */
static void model_get_item_attributes(GMenuModel *model, gint item_index, GHashTable **attributes)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(model);
	*attributes             = NULL;

	if (!self->source || item_index < 0 || item_index >= g_menu_model_get_n_items(self->source))
		return;

	*attributes =
	    g_hash_table_new_full(g_str_hash, g_str_equal, NULL, (GDestroyNotify)g_variant_unref);
	g_autoptr(GMenuAttributeIter) old_iter =
	    g_menu_model_iterate_item_attributes(self->source, item_index);
	const gchar *name = NULL;
	GVariant *value   = NULL;
	while (g_menu_attribute_iter_get_next(old_iter, &name, &value))
	{
		if (g_str_equal(name, G_MENU_ATTRIBUTE_ACTION) ||
		    g_str_equal(name, G_MENU_ATTRIBUTE_SUBMENU_ACTION))
		{
			char *mangled = unity_gtk_action_group_mangle_default(
			    g_variant_get_string(value, NULL));
			g_variant_unref(value);
			value = g_variant_ref_sink(g_variant_new_take_string(mangled));
		}
		g_hash_table_insert(*attributes, (void *)name, value);
	}
}

static void model_get_item_links(GMenuModel *model, gint item_index, GHashTable **links)
{
	UnityGtkMenuShell *self = (UnityGtkMenuShell *)model;

	*links = NULL;

	if (!self->source || item_index < 0 || item_index >= g_menu_model_get_n_items(self->source))
		return;

	*links =
	    g_hash_table_new_full(g_str_hash, g_str_equal, NULL, (GDestroyNotify)g_object_unref);
	g_autoptr(GMenuLinkIter) old_iter =
	    g_menu_model_iterate_item_links(self->source, item_index);
	const gchar *name = NULL;
	GMenuModel *value = NULL;
	while (g_menu_link_iter_get_next(old_iter, &name, &value))
	{
		g_autoptr(GMenuModel) got = value;
		g_hash_table_insert(*links, (void *)name,
		                    unity_gtk_menu_shell_new(self->group, got));
	}
}

/* ------------------------------------------------------------------ *
 * construction / teardown
 * ------------------------------------------------------------------ */

enum
{
	PROP_0,
	PROP_SOURCE_MODEL,
	PROP_MONITOR_GROUP,
	N_PROPS
};

static void register_all_items(UnityGtkMenuShell *self, int start, int end)
{
	if (!self->source)
		return;
	if (start < 0)
		start = 0;
	if (end < 0)
		end = g_menu_model_get_n_items(self->source);
	for (int i = start; i < end; i++)
	{
		g_autofree char *action         = NULL;
		g_autofree char *submenu_action = NULL;
		g_autoptr(GVariant) target      = NULL;
		g_menu_model_get_item_attribute(self->source, i, G_MENU_ATTRIBUTE_ACTION, "s",
		                                &action);
		g_menu_model_get_item_attribute(self->source, i, G_MENU_ATTRIBUTE_SUBMENU_ACTION,
		                                "s", &submenu_action);
		target = g_menu_model_get_item_attribute_value(self->source, i,
		                                               G_MENU_ATTRIBUTE_TARGET, NULL);
		if (submenu_action)
			unity_gtk_action_group_register_action_state(self->group, submenu_action,
			                                             NULL);
		if (action)
			unity_gtk_action_group_register_action_state(self->group, action, target);
	}
}

static void on_source_items_changed(GMenuModel *source, gint position, gint removed, gint added,
                                    gpointer user_data)
{
	UnityGtkMenuShell *self = user_data;
	register_all_items(self, position, position + added);
	g_menu_model_items_changed(G_MENU_MODEL(self), position, removed, added);
}

static void unity_gtk_menu_shell_set_property(GObject *object, guint id, const GValue *value,
                                              GParamSpec *pspec)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(object);

	switch (id)
	{
	case PROP_SOURCE_MODEL:
	{
		GMenuModel *source        = g_value_dup_object(value);
		g_autoptr(GMenuModel) old = self->source;
		if (old)
			g_signal_handlers_disconnect_by_data(old, self);

		self->source = source;
		if (source)
			g_signal_connect(source, "items-changed",
			                 G_CALLBACK(on_source_items_changed), self);
		break;
	}
	case PROP_MONITOR_GROUP:
		if (self->group != NULL)
			return;
		self->group = g_value_dup_object(value);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void unity_gtk_menu_shell_get_property(GObject *object, guint id, GValue *value,
                                              GParamSpec *pspec)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(object);

	switch (id)
	{
	case PROP_SOURCE_MODEL:
		g_value_set_object(value, self->source);
		break;
	case PROP_MONITOR_GROUP:
		g_value_set_object(value, self->group);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		break;
	}
}

static void unity_gtk_menu_shell_dispose(GObject *object)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(object);

	if (self->source)
		g_signal_handlers_disconnect_by_data(self->source, self);

	g_clear_object(&self->source);
	g_clear_object(&self->group);
	G_OBJECT_CLASS(unity_gtk_menu_shell_parent_class)->dispose(object);
}

static void unity_gtk_menu_shell_constructed(GObject *object)
{
	UnityGtkMenuShell *self = UNITY_GTK_MENU_SHELL(object);
	if (self->source)
		register_all_items(self, -1, -1);

	G_OBJECT_CLASS(unity_gtk_menu_shell_parent_class)->constructed(object);
}

static void unity_gtk_menu_shell_class_init(UnityGtkMenuShellClass *klass)
{
	GObjectClass *object_class   = G_OBJECT_CLASS(klass);
	GMenuModelClass *model_class = G_MENU_MODEL_CLASS(klass);

	object_class->constructed  = unity_gtk_menu_shell_constructed;
	object_class->get_property = unity_gtk_menu_shell_get_property;
	object_class->set_property = unity_gtk_menu_shell_set_property;
	object_class->dispose      = unity_gtk_menu_shell_dispose;

	model_class->is_mutable          = model_is_mutable;
	model_class->get_n_items         = model_get_n_items;
	model_class->get_item_attributes = model_get_item_attributes;
	model_class->get_item_links      = model_get_item_links;

	{
		static GParamSpec *pspecs[N_PROPS];

		pspecs[PROP_SOURCE_MODEL] =
		    g_param_spec_object("model", NULL, NULL, G_TYPE_MENU_MODEL,
		                        G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY |
		                            G_PARAM_STATIC_STRINGS);
		pspecs[PROP_MONITOR_GROUP] =
		    g_param_spec_object("action-group", NULL, NULL, G_TYPE_ACTION_GROUP,
		                        G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY |
		                            G_PARAM_STATIC_STRINGS);
		g_object_class_install_properties(object_class, N_PROPS, pspecs);
	}
}

static void unity_gtk_menu_shell_init(UnityGtkMenuShell *self)
{
	self->group = NULL;
}