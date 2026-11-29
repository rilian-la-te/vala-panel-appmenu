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

extern GObject *appmenu_get_applicable_backend();

gpointer appmenu_wayland_display = NULL;

void global_menu_set_wayland_display(gpointer display)
{
	appmenu_wayland_display = display;
}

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

static void global_menu_provider_init(GlobalMenuProvider *self)
{
	self->backend = APPMENU_BACKEND(appmenu_get_applicable_backend());
	if (self->backend)
		g_signal_connect(self->backend, "active-model-changed",
		                 G_CALLBACK(on_backend_active_model_changed), self);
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
	G_OBJECT_CLASS(klass)->dispose = global_menu_provider_dispose;
	global_menu_provider_signals[GLOBAL_MENU_PROVIDER_CONTENT_UPDATED_SIGNAL] =
	    g_signal_new("content-updated", global_menu_provider_get_type(), G_SIGNAL_RUN_LAST, 0,
	                 NULL, NULL, g_cclosure_marshal_VOID__VOID, G_TYPE_NONE, 0);
}
