/*
 * appmenu-gtk-module
 * Copyright 2012 Canonical Ltd.
 * Copyright (C) 2015-2017 Konstantin Pugin <ria.freelander@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU Lesser General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * Authors: Ryan Lortie <desrt@desrt.ca>
 *          William Hua <william.hua@canonical.com>
 *          Konstantin Pugin <ria.freelander@gmail.com>
 *          Lester Carballo Perez <lestcape@gmail.com>
 */

#ifndef DATASTRUCTS_H
#define DATASTRUCTS_H

#include <gtk/gtk.h>
#include <stdbool.h>

typedef struct _WindowData WindowData;

G_GNUC_INTERNAL GQuark window_data_quark(void);
G_GNUC_INTERNAL WindowData *window_data_new(void);
G_GNUC_INTERNAL WindowData *window_data_copy(WindowData *source);
G_GNUC_INTERNAL WindowData *gtk_window_get_window_data(GtkWindow *window);
G_GNUC_INTERNAL void window_data_free(gpointer data);
G_DEFINE_AUTOPTR_CLEANUP_FUNC(WindowData, window_data_free);

#endif // DATASTRUCTS_H
