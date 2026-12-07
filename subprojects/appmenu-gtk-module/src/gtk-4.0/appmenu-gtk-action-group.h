/* SPDX-License-Identifier: LGPL-3.0-or-later */
#pragma once

#include <gtk/gtk.h>

G_BEGIN_DECLS

#define UNITY_GTK_TYPE_ACTION_GROUP (unity_gtk_action_group_get_type())
G_DECLARE_FINAL_TYPE(UnityGtkActionGroup, unity_gtk_action_group,
                     UNITY_GTK, ACTION_GROUP, GObject)

/* Builds the group bound to @widget; monitors are attached to it and dropped when
 * it is destroyed. */
G_GNUC_INTERNAL UnityGtkActionGroup *unity_gtk_action_group_new(GtkWidget *widget);

G_GNUC_INTERNAL char *unity_gtk_action_group_mangle_default(const char *action_name);
G_GNUC_INTERNAL void unity_gtk_action_group_register_action_state(UnityGtkActionGroup *group, const char* nomangle, GVariant* target);

G_END_DECLS
