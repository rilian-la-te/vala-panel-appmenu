// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once

#include <glib.h>

G_BEGIN_DECLS

extern gpointer appmenu_wayland_display;

typedef void (*AppmenuMateChanged)(gboolean active, const char *app_id, const char *title,
                                   guint pid, const char *service_name, const char *object_path,
                                   gpointer data);

gboolean appmenu_mate_wayland_available(void);
gboolean appmenu_mate_wayland_start(AppmenuMateChanged changed, gpointer data);
void appmenu_mate_wayland_stop(void);

G_END_DECLS
