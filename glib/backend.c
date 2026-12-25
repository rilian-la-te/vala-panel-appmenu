// SPDX-License-Identifier: LGPL-3.0-or-later

#include <gio/gio.h>
#include <glib-object.h>
#include <glib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "backend.h"
#include "helper.h"
#include "registrar.h"

enum
{
	APPMENU_BACKEND_ACTIVE_MODEL_CHANGED_SIGNAL,
	APPMENU_BACKEND_NUM_SIGNALS
};
static guint appmenu_backend_signals[APPMENU_BACKEND_NUM_SIGNALS] = { 0 };

enum
{
	APPMENU_BACKEND_PROP_NULL = 0,
	APPMENU_BACKEND_PROP_ICONS,
	APPMENU_BACKEND_NUM_PROPS
};
static GParamSpec *properties[APPMENU_BACKEND_NUM_PROPS] = { NULL };

G_DEFINE_ABSTRACT_TYPE(AppmenuBackend, appmenu_backend, G_TYPE_OBJECT)

AppmenuRegistrar *appmenu_backend_proxy         = NULL;
GlobalMenuTitleFilter appmenu_backend_title_filter = NULL;

static GObject *appmenu_backend_constructor(GType type, guint n_construct_properties,
                                            GObjectConstructParam *construct_properties);

void appmenu_backend_update_helper(AppmenuBackend *self)
{
	AppmenuBackendClass *klass;

	g_return_if_fail(self != NULL);

	klass = APPMENU_BACKEND_GET_CLASS(self);
	if (klass->update_helper != NULL)
		klass->update_helper(self);

	if (self->helper)
		g_object_set(self->helper, "icons", self->icons, NULL);
}

static GObject *appmenu_backend_constructor(GType type, guint n_construct_properties,
                                            GObjectConstructParam *construct_properties)
{
	GObjectClass *parent_class = G_OBJECT_CLASS(appmenu_backend_parent_class);
	GObject *obj =
	    parent_class->constructor(type, n_construct_properties, construct_properties);
	g_autoptr(GError) error        = NULL;
	g_autoptr(GDBusConnection) con = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);

	if (error != NULL)
	{
		fprintf(stderr, "%s\n", error->message);
	}
	else
	{
		g_dbus_connection_call(con, "org.valapanel.AppMenu.Registrar",
		                       "/org/valapanel/AppMenu/Registrar",
		                       "org.valapanel.AppMenu.Registrar", "Reference", NULL, NULL,
		                       G_DBUS_CALL_FLAGS_NONE, -1, NULL, NULL, NULL);
	}

	return obj;
}

static void appmenu_backend_dispose(GObject *obj)
{
	AppmenuBackend *self = APPMENU_BACKEND(obj);
	g_autoptr(GError) error        = NULL;
	g_autoptr(GDBusConnection) con = g_bus_get_sync(G_BUS_TYPE_SESSION, NULL, &error);

	if (error)
	{
		fprintf(stderr, "%s\n", error->message);
	}
	else
	{
		g_dbus_connection_call(con, "org.valapanel.AppMenu.Registrar",
		                       "/org/valapanel/AppMenu/Registrar",
		                       "org.valapanel.AppMenu.Registrar", "UnReference", NULL, NULL,
		                       G_DBUS_CALL_FLAGS_NO_AUTO_START, -1, NULL, NULL, NULL);
	}

	g_clear_object(&self->helper);
	G_OBJECT_CLASS(appmenu_backend_parent_class)->dispose(obj);
}

static void appmenu_backend_icons_changed(AppmenuBackend *self)
{
	if (self->helper != NULL)
		g_object_set(self->helper, "icons", self->icons, NULL);
}

static void appmenu_backend_set_property(GObject *obj, guint property_id, const GValue *value,
                                         GParamSpec *pspec)
{
	AppmenuBackend *self = APPMENU_BACKEND(obj);

	switch (property_id) {
	case APPMENU_BACKEND_PROP_ICONS:
		self->icons = g_value_get_boolean(value);
		appmenu_backend_icons_changed(self);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, property_id, pspec);
		break;
	}
}

static void appmenu_backend_get_property(GObject *obj, guint property_id, GValue *value,
                                         GParamSpec *pspec)
{
	AppmenuBackend *self = APPMENU_BACKEND(obj);

	switch (property_id) {
	case APPMENU_BACKEND_PROP_ICONS:
		g_value_set_boolean(value, self->icons);
		break;
	default:
		G_OBJECT_WARN_INVALID_PROPERTY_ID(obj, property_id, pspec);
		break;
	}
}

static void appmenu_backend_init(AppmenuBackend *self)
{
	self->type   = APPMENU_MODEL_TYPE_NONE;
	self->helper = NULL;
	self->icons  = FALSE;
}

static void appmenu_backend_class_init(AppmenuBackendClass *klass)
{
	appmenu_backend_parent_class        = g_type_class_peek_parent(klass);
	G_OBJECT_CLASS(klass)->constructor  = appmenu_backend_constructor;
	G_OBJECT_CLASS(klass)->dispose      = appmenu_backend_dispose;
	G_OBJECT_CLASS(klass)->set_property = appmenu_backend_set_property;
	G_OBJECT_CLASS(klass)->get_property = appmenu_backend_get_property;
	appmenu_backend_signals[APPMENU_BACKEND_ACTIVE_MODEL_CHANGED_SIGNAL] =
	    g_signal_new("active-model-changed", appmenu_backend_get_type(), G_SIGNAL_RUN_LAST, 0,
	                 NULL, NULL, g_cclosure_marshal_VOID__VOID, G_TYPE_NONE, 0);
	properties[APPMENU_BACKEND_PROP_ICONS] = g_param_spec_boolean(
	    "icons", "icons", "Whether menu items should carry their icons", FALSE,
	    (GParamFlags)(G_PARAM_CONSTRUCT | G_PARAM_READWRITE | G_PARAM_STATIC_STRINGS));

	g_object_class_install_properties(G_OBJECT_CLASS(klass), APPMENU_BACKEND_NUM_PROPS, properties);
	g_clear_object(&appmenu_backend_proxy);
	appmenu_backend_proxy = g_object_new(appmenu_registrar_get_type(), NULL);
}
