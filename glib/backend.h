// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <gio/gio.h>
#include "helper.h"
#include "registrar.h"
#include "provider.h"

G_BEGIN_DECLS

G_DECLARE_ANY_TYPE(AppmenuBackend, appmenu_backend, APPMENU, BACKEND, GObject)

extern AppmenuRegistrar *appmenu_backend_proxy;
extern GlobalMenuTitleFilter appmenu_backend_title_filter;

struct _AppmenuBackend {
	GObject parent_instance;
	AppmenuModelType type;
	AppmenuHelper* helper;
	gboolean icons;
};

struct _AppmenuBackendClass {
	GObjectClass parent_class;
	void (*update_helper) (AppmenuBackend* self);
    gpointer padding[10];
};

void appmenu_backend_update_helper(AppmenuBackend *self);

G_END_DECLS
