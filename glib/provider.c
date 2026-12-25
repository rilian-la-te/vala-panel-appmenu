// SPDX-License-Identifier: LGPL-3.0-or-later

#include "provider.h"
#include "backend.h"
#include "glib-object.h"

struct _GlobalMenuProvider
{
	GObject parent;
	AppmenuBackend *backend;
};

enum
{
	GLOBAL_MENU_PROVIDER_CONTENT_UPDATED_SIGNAL,
	GLOBAL_MENU_PROVIDER_NUM_SIGNALS
};
static guint global_menu_provider_signals[GLOBAL_MENU_PROVIDER_NUM_SIGNALS] = { 0 };

enum
{
	GLOBAL_MENU_PROVIDER_PROP_NULL = 0,
	GLOBAL_MENU_PROVIDER_PROP_ICONS,
	GLOBAL_MENU_PROVIDER_NUM_PROPS
};
static GParamSpec *global_menu_provider_properties[GLOBAL_MENU_PROVIDER_NUM_PROPS] = { NULL };

extern GObject *appmenu_get_applicable_backend();

G_DEFINE_TYPE(GlobalMenuProvider, global_menu_provider, G_TYPE_OBJECT);

GlobalMenuProvider *global_menu_provider_new()
{
	return g_object_new(global_menu_provider_get_type(), NULL);
}

GMenuModel *global_menu_provider_get_menu(GlobalMenuProvider *self)
{
	if (self->backend && self->backend->helper && self->backend->helper->menu)
		return self->backend->helper->menu;

	return NULL;
}

GHashTable *global_menu_provider_get_actions(GlobalMenuProvider *self)
{
	if (self->backend && self->backend->helper && self->backend->helper->actions)
		return self->backend->helper->actions;

	return NULL;
}

void global_menu_provider_set_title_filter(GlobalMenuProvider *self, GlobalMenuTitleFilter filter)
{
    appmenu_backend_title_filter = filter;
}

static void on_backend_active_model_changed(AppmenuBackend *backend, gpointer data)
{
	GlobalMenuProvider *self = GLOBAL_MENU_PROVIDER(data);
	g_signal_emit(self,
	              global_menu_provider_signals[GLOBAL_MENU_PROVIDER_CONTENT_UPDATED_SIGNAL], 0);
}

static void on_backend_icons_changed(AppmenuBackend *backend, GParamSpec *pspec, gpointer data)
{
	GlobalMenuProvider *self = GLOBAL_MENU_PROVIDER(data);
	g_object_notify_by_pspec(G_OBJECT(self), global_menu_provider_properties[GLOBAL_MENU_PROVIDER_PROP_ICONS]);
}

static void global_menu_provider_set_property(GObject *data, guint property_id,
                                              const GValue *value, GParamSpec *pspec)
{
	GlobalMenuProvider *self = GLOBAL_MENU_PROVIDER(data);

	switch (property_id) {
	case GLOBAL_MENU_PROVIDER_PROP_ICONS:
		if (self->backend != NULL)
			g_object_set(self->backend, "icons", g_value_get_boolean(value), NULL);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(data, property_id, pspec);
		break;
	}
}

static void global_menu_provider_get_property(GObject *data, guint property_id, GValue *value,
                                              GParamSpec *pspec)
{
	GlobalMenuProvider *self = GLOBAL_MENU_PROVIDER(data);

	switch (property_id) {
	case GLOBAL_MENU_PROVIDER_PROP_ICONS:
		{
			gboolean icons = TRUE;
			if (self->backend != NULL)
				g_object_get(self->backend, "icons", &icons, NULL);
			g_value_set_boolean(value, icons);
		}
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(data, property_id, pspec);
		break;
	}
}

static void global_menu_provider_init(GlobalMenuProvider *self)
{
	self->backend = APPMENU_BACKEND(appmenu_get_applicable_backend());
	if (self->backend) {
		g_signal_connect(self->backend, "active-model-changed",
	                 G_CALLBACK(on_backend_active_model_changed), self);
		g_signal_connect(self->backend, "notify::icons",
	                 G_CALLBACK(on_backend_icons_changed), self);
	}
}

static void global_menu_provider_dispose(GObject *data)
{
	GlobalMenuProvider *self = GLOBAL_MENU_PROVIDER(data);
	if (self->backend)
		g_signal_handlers_disconnect_by_data(self->backend, self);
	g_clear_object(&self->backend);
}

static void global_menu_provider_class_init(GlobalMenuProviderClass *klass)
{
	G_OBJECT_CLASS(klass)->dispose      = global_menu_provider_dispose;
	G_OBJECT_CLASS(klass)->set_property = global_menu_provider_set_property;
	G_OBJECT_CLASS(klass)->get_property = global_menu_provider_get_property;
	global_menu_provider_signals[GLOBAL_MENU_PROVIDER_CONTENT_UPDATED_SIGNAL] =
	    g_signal_new("content-updated", global_menu_provider_get_type(), G_SIGNAL_RUN_LAST, 0,
	                 NULL, NULL, g_cclosure_marshal_VOID__VOID, G_TYPE_NONE, 0);
	global_menu_provider_properties[GLOBAL_MENU_PROVIDER_PROP_ICONS] = g_param_spec_boolean(
	    "icons", "icons", "Whether menu items should carry their icons", FALSE,
	    (GParamFlags)(G_PARAM_CONSTRUCT | G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

	g_object_class_install_properties(G_OBJECT_CLASS(klass), GLOBAL_MENU_PROVIDER_NUM_PROPS,
	                                  global_menu_provider_properties);
}
