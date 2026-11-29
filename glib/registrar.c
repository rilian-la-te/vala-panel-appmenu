// SPDX-License-Identifier: LGPL-3.0-or-later

#include <stdbool.h>

#include "registrar-interface.h"
#include "registrar.h"

#define DBUS_NAME "com.canonical.AppMenu.Registrar"
#define REG_IFACE "com.canonical.AppMenu.Registrar"
#define REG_OBJECT "/com/canonical/AppMenu/Registrar"

struct _AppmenuRegistrar
{
	GObject parent;
	gboolean have_registrar;
	RegistrarXml *outer_registrar;
	GDBusConnection *bus;
};

enum
{
	SIGNAL_NONE,
	SIGNAL_WINDOW_REGISTERED,
	SIGNAL_WINDOW_UNREGISTERED,
	SIGNAL_REGISTRAR_CHANGED,
	SIGNAL_ALL
};

static guint registrar_signals[SIGNAL_ALL];

G_DEFINE_TYPE(AppmenuRegistrar, appmenu_registrar, G_TYPE_OBJECT)

static void on_name_owner_changed(GDBusProxy *xml, GParamSpec *pspec, gpointer data)
{
	AppmenuRegistrar *self = APPMENU_REGISTRAR(data);
	self->have_registrar   = !!g_dbus_proxy_get_name_owner(xml);
	g_signal_emit(self, registrar_signals[SIGNAL_REGISTRAR_CHANGED], 0, self->have_registrar);
}

static void on_window_registered(RegistrarXml *xml, uint window, const char *bus_name,
                                 const char *object_path, gpointer data)
{
	AppmenuRegistrar *self = APPMENU_REGISTRAR(data);
	g_signal_emit(self, registrar_signals[SIGNAL_WINDOW_REGISTERED], 0, window, bus_name,
	              object_path);
}

static void on_window_unregstered(RegistrarXml *xml, uint window, gpointer data)
{
	AppmenuRegistrar *self = APPMENU_REGISTRAR(data);
	g_signal_emit(self, registrar_signals[SIGNAL_WINDOW_UNREGISTERED], 0, window);
}

static void appmenu_registrar_on_registrar_created(GObject *xml, GAsyncResult *res, void *data)
{
	AppmenuRegistrar *self = APPMENU_REGISTRAR(data);
	self->outer_registrar  = registrar_xml_proxy_new_finish(res, NULL);
	if (!self->outer_registrar)
		return;
	g_signal_connect(self->outer_registrar, "notify::g-name-owner",
	                 G_CALLBACK(on_name_owner_changed), self);
	g_signal_connect(self->outer_registrar, "window-registered",
	                 G_CALLBACK(on_window_registered), self);
	g_signal_connect(self->outer_registrar, "window-unregistered",
	                 G_CALLBACK(on_window_unregstered), self);
	on_name_owner_changed(G_DBUS_PROXY(self->outer_registrar), NULL, self);
}

static void appmenu_registrar_init(AppmenuRegistrar *self)
{
	self->have_registrar  = FALSE;
	self->bus             = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, NULL);
	self->outer_registrar = NULL;
	registrar_xml_proxy_new_for_bus(G_BUS_TYPE_SESSION, G_DBUS_PROXY_FLAGS_NONE, DBUS_NAME,
	                                REG_OBJECT, NULL, appmenu_registrar_on_registrar_created,
	                                self);
}

void appmenu_registrar_get_menu_for_window(AppmenuRegistrar *self, uint window, char **name,
                                           char **path)
{
	if (!self || !name || !*name || !path || !*path || !self->have_registrar)
		return;

	if (!registrar_xml_call_get_menu_for_window_sync(self->outer_registrar, window, name, path,
	                                                 NULL, NULL))
	{
		*name = g_strdup("");
		*path = g_strdup("/");
	}
}

static void appmenu_registrar_dispose(GObject *data)
{
	AppmenuRegistrar *self = APPMENU_REGISTRAR(data);
	g_signal_handlers_disconnect_by_data(self->outer_registrar, self);
	g_clear_object(&self->outer_registrar);
	g_clear_object(&self->bus);
	G_OBJECT_CLASS(appmenu_registrar_parent_class)->dispose(data);
}

static void appmenu_registrar_class_init(AppmenuRegistrarClass *klass)
{
	GObjectClass *obj = G_OBJECT_CLASS(klass);
	obj->dispose      = appmenu_registrar_dispose;

	GType owner_type = G_TYPE_FROM_CLASS(klass);

	registrar_signals[SIGNAL_REGISTRAR_CHANGED] =
	    g_signal_new("registrar-changed", owner_type, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
	                 G_TYPE_NONE, 1, G_TYPE_BOOLEAN);

	registrar_signals[SIGNAL_WINDOW_REGISTERED] =
	    g_signal_new("window-registered", owner_type, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
	                 G_TYPE_NONE, 3, G_TYPE_UINT, G_TYPE_STRING, G_TYPE_STRING);

	registrar_signals[SIGNAL_WINDOW_UNREGISTERED] =
	    g_signal_new("window-unregistered", owner_type, G_SIGNAL_RUN_LAST, 0, NULL, NULL, NULL,
	                 G_TYPE_NONE, 1, G_TYPE_UINT);
}
