/* SPDX-License-Identifier: LGPL-3.0-or-later */

/**
 * UnityGtkActionGroup:
 *
 * A #GActionGroup whose entries are registered from the action names seen while
 * translating widgets, and whose presence and state are probed through monitor
 * widgets rather than through the application action groups themselves.
 */

#include "appmenu-gtk-action-group.h"
#include "appmenu-gtk-menu-shell.h"

#include <string.h>

static void unity_gtk_action_group_action_group_init(GActionGroupInterface *iface);

/* ------------------------------------------------------------------ *
 * monitor model attribute names
 * ------------------------------------------------------------------ */
#define G_MENU_ATTRIBUTE_ACCEL "accel"
#define G_MENU_ATTRIBUTE_SUBMENU_ACTION "submenu-action"
#define G_MENU_ATTRIBUTE_HIDDEN_WHEN "hidden-when"
#define G_MENU_ATTRIBUTE_VERB_ICON "verb-icon"
#define G_MENU_HIDDEN_WHEN_ACTION_MISSING "action-missing"
#define G_MENU_HIDDEN_WHEN_ACTION_DISABLED "action-disabled"

#define DEFAULT_PREFIX "unity"
struct _UnityGtkActionGroup
{
	GObject parent_instance;

	/*< private >*/
	GWeakRef host;       /* the constructor widget monitors are attached to */
	GHashTable *entries; /* dotted action name -> struct _Entry */
	GtkWidget *popover;  /* GtkPopoverMenu monitor widget (NULL once unparented) */
	GMenu *model; /* a checker model - it is a special model which has only submenus for each
	                 actions labeled by unmangled name */
};

G_DEFINE_TYPE_WITH_CODE(UnityGtkActionGroup, unity_gtk_action_group, G_TYPE_OBJECT,
                        G_IMPLEMENT_INTERFACE(G_TYPE_ACTION_GROUP,
                                              unity_gtk_action_group_action_group_init))

char *unity_gtk_action_group_mangle_default(const char *action_name)
{
	return g_strdup_printf("%s.%s", "unity", action_name);
}

static GtkStack *gtk_popover_menu_get_stack(GtkPopoverMenu *menu)
{
	GtkWidget *sw    = gtk_popover_get_child(GTK_POPOVER(menu));
	GtkWidget *vp    = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(sw));
	GtkWidget *stack = gtk_viewport_get_child(GTK_VIEWPORT(vp));

	return GTK_STACK(stack);
}

static int find_submenu_id_by_label(GMenuModel *model, const gchar *target_label)
{
	g_return_val_if_fail(G_IS_MENU_MODEL(model), -1);
	g_return_val_if_fail(target_label != NULL, -1);

	gint n_items = g_menu_model_get_n_items(model);

	for (gint i = 0; i < n_items; i++)
	{
		g_autofree char *label = NULL;
		gboolean has_label =
		    g_menu_model_get_item_attribute(model, i, G_MENU_ATTRIBUTE_LABEL, "s", &label);
		GMenuModel* submenu = g_menu_model_get_item_link(model, i, G_MENU_LINK_SUBMENU);
		if (submenu)
		{
			if (has_label && g_strcmp0(label, target_label) == 0)
				return i;
		}
	}

	return -1;
}

struct _UnityGtkAction
{
	UnityGtkActionGroup *group; /* unowned */
	char *unmangled;
	GMenu *submenu;
	GVariantType *state_type;
	GVariant *state;
	GListModel *widgets;
	bool missing;
	bool enabled;
	bool selected; /* radio only: state is the one of the selected item, not just of some item */
};

/* g_action_print_detailed_name() only takes the names g_action_name_is_valid() does, but GTK takes
 * others too (e.g. with underscores). Both forms are read by g_action_parse_detailed_name() */
static char *unity_gtk_action_print_detailed_name(const char *name, GVariant *target)
{
	if (g_action_name_is_valid(name))
		return g_action_print_detailed_name(name, target);

	g_autofree char *value = g_variant_print(target, TRUE);
	return g_strdup_printf("%s(%s)", name, value);
}

static char *unity_gtk_action_encode_for_label(const char *str)
{
	return g_base64_encode((const unsigned char *)str, strlen(str) + 1);
}

static char *unity_gtk_action_decode_for_label(const char *str)
{
	unsigned long len;
	return (char *)g_base64_decode(str, &len);
}

static GtkWidget *find_widget_by_text(GtkWidget *root, const char *target_text)
{
	if (!root || !target_text)
		return NULL;

	GObjectClass *klass = G_OBJECT_GET_CLASS(root);
	GParamSpec *pspec   = g_object_class_find_property(klass, "text");

	if (pspec && G_PARAM_SPEC_VALUE_TYPE(pspec) == G_TYPE_STRING)
	{
		g_autofree char *text_val = NULL;
		g_object_get(root, "text", &text_val, NULL);
		if (text_val && g_str_equal(text_val, target_text))
			return root;
	}
	for (GtkWidget *child = gtk_widget_get_first_child(root); child != NULL;
	     child            = gtk_widget_get_next_sibling(child))
	{
		GtkWidget *found = find_widget_by_text(child, target_text);
		if (found)
			return found;
	}

	return NULL;
}
static GtkAccessibleRole unity_gtk_action_get_real_role(GtkWidget *w)
{
	int br;
	g_object_get(w, "role", &br, NULL);
	return br + GTK_ACCESSIBLE_ROLE_MENU_ITEM;
}

static void unity_gtk_action_signal_state_type(struct _UnityGtkAction *self)
{
	g_action_group_action_removed(G_ACTION_GROUP(self->group), self->unmangled);
	g_action_group_action_added(G_ACTION_GROUP(self->group), self->unmangled);
}

/* Takes the state from an item's widget, returns whether it changed */
static bool unity_gtk_action_sync_state(struct _UnityGtkAction *self, GObject *w)
{
	g_autofree char *name             = NULL;
	g_autoptr(GVariant) default_value = NULL;
	g_autofree char *text             = NULL;
	gboolean active;

	if (!self->state_type)
		return false;

	g_object_get(w, "text", &text, "active", &active, NULL);
	if (!text)
		return false;
	g_autofree char *decoded = unity_gtk_action_decode_for_label(text);
	if (!g_action_parse_detailed_name(decoded, &name, &default_value, NULL) ||
	    !g_str_equal(name, self->unmangled))
		return false;

	bool have_target = !!default_value;
	if (!default_value)
		default_value = g_variant_ref_sink(g_variant_new_boolean(active));
	if (!active && have_target)
		return false;

	bool was_selected = self->selected;
	self->selected    = true;
	if (self->state && g_variant_equal(self->state, default_value))
		return have_target && !was_selected;

	g_clear_pointer(&self->state, g_variant_unref);
	self->state = g_variant_ref(default_value);
	return true;
}

static void unity_gtk_action_widget_notify(GObject *w, GParamSpec *pspec, void *data)
{
	struct _UnityGtkAction *self = (struct _UnityGtkAction *)data;
	if (g_str_equal(pspec->name, "sensitive"))
	{
		gboolean enabled = gtk_widget_get_sensitive(GTK_WIDGET(w));
		if (self->enabled != enabled)
		{
			self->enabled = enabled;
			g_action_group_action_enabled_changed(G_ACTION_GROUP(self->group),
			                                      self->unmangled, self->enabled);
		}
	}
	else if (g_str_equal(pspec->name, "active"))
	{
		if (unity_gtk_action_sync_state(self, w))
			g_action_group_action_state_changed(G_ACTION_GROUP(self->group),
			                                    self->unmangled, self->state);
	}
	else if (g_str_equal(pspec->name, "role"))
	{
		GtkAccessibleRole role            = unity_gtk_action_get_real_role(GTK_WIDGET(w));
		const GVariantType *proposed_type = NULL;
		if (role == GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX)
			proposed_type = G_VARIANT_TYPE_BOOLEAN;
		else if (role == GTK_ACCESSIBLE_ROLE_MENU_ITEM_RADIO)
			proposed_type = G_VARIANT_TYPE_STRING;
		if (!proposed_type)
			return; // We should not check changes to normal
		bool type_changed =
		    (!self->state_type || !g_variant_type_equal(self->state_type, proposed_type));
		if (type_changed)
		{
			self->state_type = (GVariantType *)proposed_type;
			unity_gtk_action_signal_state_type(self);
		}
	}
}

static GtkWidget *unity_gtk_action_get_widget_by_state(struct _UnityGtkAction *self,
                                                       GVariant *state)
{
	g_autofree char *submenu_label = g_strdup_printf("%s+submenu", self->unmangled);
	GtkStack *stack        = gtk_popover_menu_get_stack(GTK_POPOVER_MENU(self->group->popover));
	GtkWidget *box         = gtk_stack_get_child_by_name(stack, submenu_label);
	g_autofree char *label = NULL;
	bool no_state = self->state_type && g_variant_type_equal(self->state_type, G_VARIANT_TYPE_BOOLEAN);
	if (state && !no_state)
		label = unity_gtk_action_print_detailed_name(self->unmangled, state);
	else
		label = g_strdup(self->unmangled);
	g_autofree char *encoded = unity_gtk_action_encode_for_label(label);
	return find_widget_by_text(box, encoded);
}

static GtkWidget *unity_gtk_action_get_main_widget(struct _UnityGtkAction *self)
{
	return unity_gtk_action_get_widget_by_state(self, self->state);
}

static bool check_missing_item_in_batch(struct _UnityGtkAction *self, GListModel *list, int start,
                                        int end)
{
	g_autofree char *missing_label = g_strdup_printf("%s+missing", self->unmangled);
	g_autofree char *encoded       = unity_gtk_action_encode_for_label(missing_label);
	for (int i = start; i < end; i++)
	{
		g_autofree char *text  = NULL;
		g_autoptr(GtkWidget) w = g_list_model_get_item(list, i);
		g_object_get(G_OBJECT(w), "text", &text, NULL);
		if (text && g_str_equal(text, encoded))
			return true;
	}
	return false;
}

static void connect_widgets(struct _UnityGtkAction *self, GListModel *list, int start,
                                        int end)
{
	g_autofree char *missing_label = g_strdup_printf("%s+missing", self->unmangled);
	g_autofree char *encoded       = unity_gtk_action_encode_for_label(missing_label);
	for (int i = start; i < end; i++)
	{
		g_autofree char *text  = NULL;
		g_autoptr(GtkWidget) w = g_list_model_get_item(list, i);
		g_object_get(G_OBJECT(w), "text", &text, NULL);
		if (text && g_str_equal(text, encoded))
			continue;
		if (!g_signal_handler_find(w, G_SIGNAL_MATCH_FUNC, 0, 0, NULL, unity_gtk_action_widget_notify, NULL)) 
			g_signal_connect(w, "notify", G_CALLBACK(unity_gtk_action_widget_notify), self);
		/* Added already active: there won't be a notification */
		if (self->state_type && g_variant_type_equal(self->state_type, G_VARIANT_TYPE_STRING) &&
		    unity_gtk_action_sync_state(self, G_OBJECT(w)))
			g_action_group_action_state_changed(G_ACTION_GROUP(self->group),
			                                    self->unmangled, self->state);
	}
}

static void state_type(struct _UnityGtkAction *self)
{
	GtkWidget *main_widget = unity_gtk_action_get_main_widget(self);
	GtkAccessibleRole role = unity_gtk_action_get_real_role(main_widget);
	if (role == GTK_ACCESSIBLE_ROLE_MENU_ITEM_CHECKBOX)
	{
		gboolean active  = false;
		self->state_type = (GVariantType *)G_VARIANT_TYPE_BOOLEAN;
		g_object_get(G_OBJECT(main_widget), "active", &active, NULL);
		self->state = g_variant_ref_sink(g_variant_new_boolean(active));
	}
	if (role == GTK_ACCESSIBLE_ROLE_MENU_ITEM_RADIO)
	{
		/* The selected item isn't always the first one */
		self->state_type = (GVariantType *)G_VARIANT_TYPE_STRING;
		for (guint i = 0; i < g_list_model_get_n_items(self->widgets); i++)
		{
			g_autoptr(GObject) w = g_list_model_get_item(self->widgets, i);
			unity_gtk_action_sync_state(self, w);
		}
	}
	self->missing = !check_missing_item_in_batch(self, self->widgets, 0,
	                                             g_list_model_get_n_items(self->widgets));
	if (!self->missing)
		g_action_group_action_added(G_ACTION_GROUP(self->group), self->unmangled);
}

static void unity_gtk_action_widgets_changed(GListModel *list, guint pos, guint removed,
                                             guint added, void *data)
{
	struct _UnityGtkAction *self = (struct _UnityGtkAction *)data;
	bool missing                 = self->missing;
	if (added) {
		self->missing =
		    self->missing && !check_missing_item_in_batch(self, list, pos, added + pos);
		connect_widgets(self, list, pos, added + pos);
	}
	else
		self->missing =
		    !check_missing_item_in_batch(self, list, 0, g_list_model_get_n_items(list));
	if (missing != self->missing)
	{
		if (self->missing)
			g_action_group_action_removed(G_ACTION_GROUP(self->group), self->unmangled);
		else
			g_action_group_action_added(G_ACTION_GROUP(self->group), self->unmangled);
	}
}

static void unity_gtk_action_connect_widgets(struct _UnityGtkAction *self)
{
	GtkWidget *main_button = unity_gtk_action_get_main_widget(self);
	GtkWidget *main_box    = gtk_widget_get_parent(main_button);
	self->widgets          = gtk_widget_observe_children(main_box);
	self->enabled          = gtk_widget_get_sensitive(GTK_WIDGET(main_button));
	g_signal_connect(main_button, "notify", G_CALLBACK(unity_gtk_action_widget_notify), self);
	connect_widgets(self, self->widgets, 0, g_list_model_get_n_items(self->widgets));
	g_signal_connect(self->widgets, "items-changed",
	                 G_CALLBACK(unity_gtk_action_widgets_changed), self);
	state_type(self);
}


static void unity_gtk_action_add_state(struct _UnityGtkAction *self, GVariant *state)
{
	g_autofree char *label    = unity_gtk_action_print_detailed_name(self->unmangled, state);
	g_autofree char *encoded  = unity_gtk_action_encode_for_label(label);
	g_autoptr(GMenuItem) item = g_menu_item_new(encoded, self->unmangled);
	g_menu_item_set_attribute_value(item, G_MENU_ATTRIBUTE_TARGET, state);
	g_menu_append_item(self->submenu, item);
}

static void unity_gtk_action_change_action_state(struct _UnityGtkAction *self, GVariant *state_ref)
{
	g_autoptr(GVariant) state = g_variant_ref_sink(state_ref);
	if (!self->state_type)
		return;
	if (g_variant_type_equal(self->state_type, G_VARIANT_TYPE_BOOLEAN))
	{
		GtkWidget *main_widget = unity_gtk_action_get_main_widget(self);
		gboolean active        = false;
		g_object_get(G_OBJECT(main_widget), "active", &active, NULL);
		if (active == g_variant_get_boolean(state))
			return;
		gtk_widget_activate_action_variant(main_widget, self->unmangled, NULL); //Booleans in GTK activates without state
	}
	else if (g_variant_type_equal(self->state_type, G_VARIANT_TYPE_STRING))
	{
		g_autofree char *state_label = unity_gtk_action_print_detailed_name(self->unmangled, state);
		g_autofree char *encoded     = unity_gtk_action_encode_for_label(state_label);
		for (int i = 0; i < g_list_model_get_n_items(self->widgets); i++)
		{
			g_autofree char *text  = NULL;
			g_autoptr(GtkWidget) w = g_list_model_get_item(self->widgets, i);
			g_object_get(G_OBJECT(w), "text", &text, NULL);
			if (text && g_str_equal(text, encoded))
			{
				gtk_widget_activate(w);
				break;
			}
		}
	}
}

static struct _UnityGtkAction *unity_gtk_action_new(UnityGtkActionGroup *group,
                                                    const char *unmangled, GVariant *state)
{
	struct _UnityGtkAction *self     = g_new0(struct _UnityGtkAction, 1);
	self->unmangled                  = g_strdup(unmangled);
	self->missing                    = true;
	self->group                      = group;
	self->submenu                    = g_menu_new();
	g_autofree char *missing_label   = g_strdup_printf("%s+missing", self->unmangled);
	g_autofree char *submenu_label   = g_strdup_printf("%s+submenu", self->unmangled);
	g_autofree char *encoded_missing = unity_gtk_action_encode_for_label(missing_label);
	GMenuItem *item                  = g_menu_item_new(encoded_missing, self->unmangled);
	g_menu_item_set_attribute(item, G_MENU_ATTRIBUTE_HIDDEN_WHEN, "s",
	                          G_MENU_HIDDEN_WHEN_ACTION_MISSING);
	if (state)
		g_menu_item_set_action_and_target_value(item, self->unmangled, state);
	g_menu_append_item(self->submenu, item);
	g_object_unref(item);
	g_autofree char *encoded = unity_gtk_action_encode_for_label(self->unmangled);
	item                     = g_menu_item_new(encoded, self->unmangled);
	if (state)
	{
		self->state            = g_variant_ref_sink(state);
		g_autofree char *label = unity_gtk_action_print_detailed_name(self->unmangled, state);
		char *encoded          = unity_gtk_action_encode_for_label(label);
		g_menu_item_set_action_and_target_value(item, self->unmangled, state);
		g_menu_item_set_attribute_value(item, G_MENU_ATTRIBUTE_LABEL,
		                                g_variant_new_take_string(encoded));
	}
	g_menu_append_item(self->submenu, item);
	g_object_unref(item);
	g_menu_append_submenu(group->model, submenu_label, G_MENU_MODEL(self->submenu));
	g_idle_add_once((GSourceOnceFunc)unity_gtk_action_connect_widgets, self);
	return self;
}

static void unity_gtk_action_free(struct _UnityGtkAction *self)
{
	g_autofree char *submenu_label = g_strdup_printf("%s+submenu", self->unmangled);
	while (g_idle_remove_by_data(self))
		;
	g_clear_object(&self->widgets);
	int submenu_id = find_submenu_id_by_label(G_MENU_MODEL(self->group->model), submenu_label);
	if (submenu_id >= 0)
		g_menu_remove(self->group->model, submenu_id);
	g_free(self->unmangled);
	g_object_unref(self->submenu);
	g_clear_pointer(&self->state, g_variant_unref);
	g_free(self);
}

void unity_gtk_action_group_register_action_state(UnityGtkActionGroup *self, const char *nomangle,
                                                  GVariant *target)
{
	struct _UnityGtkAction *act = g_hash_table_lookup(self->entries, nomangle);
	if (act)
	{
		if (target)
			unity_gtk_action_add_state(act, target);
		// Ignore duplicated non-target actions
		return;
	}
	act = unity_gtk_action_new(self, nomangle, target);
	g_hash_table_insert(self->entries, g_strdup(nomangle), act);
}

/* Single source of truth for the GActionGroup query vfuncs. glib's default query_action()
 * calls the individual getters, and the default getters call query_action(), so leaving both
 * unset makes them recurse forever; implementing this one vfunc (and having every getter
 * delegate to it) breaks that cycle in both directions. */
static gboolean monitor_action_group_query_action(GActionGroup *action_group,
                                                  const char *action_name, gboolean *enabled,
                                                  const GVariantType **parameter_type,
                                                  const GVariantType **state_type,
                                                  GVariant **state_hint, GVariant **state)
{
	UnityGtkActionGroup *self   = (UnityGtkActionGroup *)action_group;
	struct _UnityGtkAction *act = g_hash_table_lookup(self->entries, action_name);
	if (enabled)
		*enabled = FALSE;
	if (parameter_type)
		*parameter_type = NULL;
	if (state_type)
		*state_type = NULL;
	if (state_hint)
		*state_hint = NULL;
	if (state)
		*state = NULL;
	if (!act || act->missing)
		return FALSE;

	if (enabled)
		*enabled = act->enabled;

	if (parameter_type)
	{
		bool is_parless = !act->state_type ||
		                  g_variant_type_equal(act->state_type, G_VARIANT_TYPE_BOOLEAN);
		*parameter_type = (act->state_type &&
		                   g_variant_type_equal(act->state_type, G_VARIANT_TYPE_STRING))
		                      ? G_VARIANT_TYPE_STRING
		                  : act->state && !is_parless ? g_variant_get_type(act->state)
		                                              : NULL;
	}

	if (state_type)
		*state_type = act->state_type;

	if (state_hint)
		*state_hint = NULL;

	if (state && act->state_type)
	{
		/* The state may be none of the items' */
		bool unselected = g_variant_type_equal(act->state_type, G_VARIANT_TYPE_STRING) &&
		                  !act->selected;
		*state = unselected || !act->state ? g_variant_ref_sink(g_variant_new_string(""))
		                                   : g_variant_ref(act->state);
	}

	return TRUE;
}

static gchar **monitor_action_group_list_actions(GActionGroup *action_group)
{
	UnityGtkActionGroup *group = (UnityGtkActionGroup *)action_group;
	GHashTableIter iter;
	gpointer key, value;
	GPtrArray *names = g_ptr_array_new();

	/* Report only actions that currently resolve. */
	g_hash_table_iter_init(&iter, group->entries);
	while (g_hash_table_iter_next(&iter, &key, &value))
	{
		struct _UnityGtkAction *e = value;
		if (!e->missing)
			g_ptr_array_add(names, g_strdup(e->unmangled));
	}
	g_ptr_array_add(names, NULL);

	return (gchar **)g_ptr_array_free(names, FALSE);
}

/* A monitor name maps back onto the source menu item it was registered from; activating that
 * item on the host widget resolves the real action against the application's action groups, just
 * as a GtkMenuItem activation does in GTK3. */
static void monitor_action_group_activate_action(GActionGroup *action_group,
                                                 const char *action_name, GVariant *parameter)
{
	UnityGtkActionGroup *self   = UNITY_GTK_ACTION_GROUP(action_group);
	struct _UnityGtkAction *act = g_hash_table_lookup(self->entries, action_name);
	GtkWidget *main_widget = unity_gtk_action_get_main_widget(act);

	if (!act || !main_widget)
		return;
	gtk_widget_activate_action_variant(main_widget, act->unmangled, parameter);
}

static void unity_gtk_action_group_change_action_state(GActionGroup *action_group,
                                                       const char *action_name, GVariant *parameter)
{
	UnityGtkActionGroup *self   = UNITY_GTK_ACTION_GROUP(action_group);
	struct _UnityGtkAction *act = g_hash_table_lookup(self->entries, action_name);
	g_autoptr(GtkWidget) host   = g_weak_ref_get(&self->host);

	if (!act || !host)
		return;
	unity_gtk_action_change_action_state(act, parameter);
}

static void unity_gtk_action_group_action_group_init(GActionGroupInterface *iface)
{
	iface->change_action_state = unity_gtk_action_group_change_action_state;
	iface->activate_action     = monitor_action_group_activate_action;
	iface->list_actions        = monitor_action_group_list_actions;
	iface->query_action        = monitor_action_group_query_action;
}

static void on_host_destroyed(GtkWidget *widget, gpointer user_data)
{
	UnityGtkActionGroup *self = user_data;
	gtk_widget_unparent(self->popover);
	g_hash_table_unref(self->entries);
	self->entries = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
	                                      (GDestroyNotify)unity_gtk_action_free);
	g_signal_handlers_disconnect_by_data(widget, self);
	g_weak_ref_set(&self->host, NULL);
}

enum
{
	PROP_0,
	PROP_WIDGET,
	N_PROPS
};

static void unity_gtk_action_group_focus_widget(GObject *h, GParamSpec *pspec, void *user_data)
{
	UnityGtkActionGroup *self = user_data;
	g_autoptr(GtkWidget) w    = NULL;
	g_autoptr(GtkWidget) host = g_weak_ref_get(&self->host);
	g_object_get(h, "focus-widget", &w, NULL);
	GtkWidget *target = w ? w : host;

	if (gtk_widget_get_parent(self->popover) == target)
		return;

	if (gtk_widget_get_parent(self->popover) != NULL)
		gtk_widget_unparent(self->popover);

	if (target)
		gtk_widget_set_parent(self->popover, target);
}

static void unity_gtk_action_group_constructed(GObject *object)
{
	UnityGtkActionGroup *self = UNITY_GTK_ACTION_GROUP(object);
	g_autoptr(GtkWidget) host = g_weak_ref_get(&self->host);
	if (host)
	{
		self->model   = g_menu_new();
		self->popover = g_object_ref_sink(gtk_popover_menu_new_from_model(G_MENU_MODEL(self->model)));
		gtk_widget_set_visible(self->popover, false);
		g_object_ref_sink(self->popover);
		GParamSpec *pspec =
		    g_object_class_find_property(G_OBJECT_GET_CLASS(host), "focus-widget");
		if (pspec && G_PARAM_SPEC_VALUE_TYPE(pspec) == GTK_TYPE_WIDGET)
		{
			g_signal_connect_object(host, "notify::focus-widget",
			                        G_CALLBACK(unity_gtk_action_group_focus_widget),
			                        self, G_CONNECT_DEFAULT);
			unity_gtk_action_group_focus_widget(G_OBJECT(host), pspec, self);
		}
		else
			gtk_widget_set_parent(self->popover, host);
	}
	G_OBJECT_CLASS(unity_gtk_action_group_parent_class)->constructed(object);
}

static void unity_gtk_action_group_get_property(GObject *object, guint id, GValue *value,
                                                GParamSpec *pspec)
{
	UnityGtkActionGroup *group = UNITY_GTK_ACTION_GROUP(object);
	g_autoptr(GtkWidget) existing = NULL;

	if (id != PROP_WIDGET)
	{
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		return;
	}

	existing = g_weak_ref_get(&group->host);
	if (existing)
		g_value_set_object(value, existing);
}

static void unity_gtk_action_group_set_property(GObject *object, guint id, const GValue *value,
                                                GParamSpec *pspec)
{
	UnityGtkActionGroup *group = UNITY_GTK_ACTION_GROUP(object);
	g_autoptr(GtkWidget) existing = NULL;
	GtkWidget *w;

	if (id != PROP_WIDGET)
	{
		G_OBJECT_WARN_INVALID_PROPERTY_ID(object, id, pspec);
		return;
	}

	w = g_value_get_object(value);
	g_return_if_fail(GTK_IS_WIDGET(w));

	existing = g_weak_ref_get(&group->host);
	if (existing)
		return; /* construct-only: first value wins */

	g_weak_ref_set(&group->host, w);
	g_signal_connect(w, "destroy", G_CALLBACK(on_host_destroyed), group);
}

static void unity_gtk_action_group_dispose(GObject *object)
{
	UnityGtkActionGroup *group = UNITY_GTK_ACTION_GROUP(object);
	g_autoptr(GtkWidget) host  = g_weak_ref_get(&group->host);

	if (host)
		g_signal_handlers_disconnect_by_data(host, group);
	if (gtk_widget_get_parent(group->popover))
		gtk_widget_unparent(group->popover);
	g_clear_object(&group->popover);
	g_clear_pointer(&group->entries, g_hash_table_unref);
	g_clear_object(&group->model);
	g_clear_object(&group->popover);
	g_weak_ref_clear(&group->host);

	G_OBJECT_CLASS(unity_gtk_action_group_parent_class)->dispose(object);
}

static void unity_gtk_action_group_class_init(UnityGtkActionGroupClass *klass)
{
	GObjectClass *object_class = G_OBJECT_CLASS(klass);
	static GParamSpec *pspecs[N_PROPS];

	object_class->get_property = unity_gtk_action_group_get_property;
	object_class->set_property = unity_gtk_action_group_set_property;
	object_class->constructed  = unity_gtk_action_group_constructed;
	object_class->dispose      = unity_gtk_action_group_dispose;

	pspecs[PROP_WIDGET] =
	    g_param_spec_object("widget", NULL, NULL, GTK_TYPE_WIDGET,
	                        G_PARAM_READWRITE | G_PARAM_CONSTRUCT_ONLY | G_PARAM_STATIC_STRINGS);
	g_object_class_install_properties(object_class, N_PROPS, pspecs);
}

UnityGtkActionGroup *unity_gtk_action_group_new(GtkWidget *widget)
{
	g_return_val_if_fail(GTK_IS_WIDGET(widget), NULL);

	return g_object_new(UNITY_GTK_TYPE_ACTION_GROUP, "widget", widget, NULL);
}

static void unity_gtk_action_group_init(UnityGtkActionGroup *group)
{
	group->entries = g_hash_table_new_full(g_str_hash, g_str_equal, g_free,
	                                       (GDestroyNotify)unity_gtk_action_free);
}