/* SPDX-License-Identifier: LGPL-3.0-or-later */

#include <gmodule.h>
#include <gio/gio.h>

#ifdef NONE
#define BACKEND_MARKER_UNQ LoaderTestBackend3
#define BACKEND_MARKER_SNAKE loader_test_backend3
#define BACKEND_MARKER_TYPE "LoaderTestBackend3"
#else
#define BACKEND_MARKER_UNQ LoaderTestBackend
#define BACKEND_MARKER_SNAKE loader_test_backend
#define BACKEND_MARKER_TYPE "LoaderTestBackend"
#endif

#define PASTE2(a, b) a##b
#define PASTE(a, b) PASTE2(a, b)
#define BACKEND_GET_TYPE PASTE(BACKEND_MARKER_SNAKE, _get_type)

typedef struct {} BACKEND_MARKER_UNQ;

GType BACKEND_GET_TYPE(void);
static gpointer dummy_copy(gpointer p) { return p; }
static void dummy_free(gpointer p) {}

G_DEFINE_BOXED_TYPE(BACKEND_MARKER_UNQ, BACKEND_MARKER_SNAKE, dummy_copy, dummy_free)


const char *g_module_check_init(GModule *module)
{
	g_module_make_resident(module);
	return NULL;
}

void gtk_module_init(void)
{
	g_type_ensure(BACKEND_GET_TYPE());
}
