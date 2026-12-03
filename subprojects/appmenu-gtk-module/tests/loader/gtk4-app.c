/* SPDX-License-Identifier: LGPL-3.0-or-later */

#include <glib.h>
#include <gtk/gtk.h>

#define BACKEND_MARKER_TYPE "LoaderTestBackend"
#define NO_DISPLAY_EXIT 77

int main(int argc, char **argv)
{
	(void) argc;
	(void) argv;

	if (!gtk_init_check() || gdk_display_get_default() == NULL)
		return NO_DISPLAY_EXIT;

#ifdef INVERTED
	return g_type_from_name(BACKEND_MARKER_TYPE) == 0 ? 0 : 1;
#else
	return g_type_from_name(BACKEND_MARKER_TYPE) != 0 ? 0 : 1;
#endif
}
