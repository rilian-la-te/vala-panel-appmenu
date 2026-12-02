/* SPDX-License-Identifier: LGPL-3.0-or-later */

#define _GNU_SOURCE
#define G_SETTINGS_ENABLE_BACKEND 1

#define GTK_IM_MODULE_EXTENSION_POINT_NAME "gtk-im-module"
#define GTK_PRINT_BACKEND_EXTENSION_POINT_NAME "gtk-print-backend"
#define GTK_MEDIA_FILE_EXTENSION_POINT_NAME "gtk-media-file"

#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <gio/gio.h>
#include <gio/gsettingsbackend.h>
#include <gmodule.h>

#include "blacklist.h"
#include "consts.h"
#include "settings.h"

#ifndef APPMENU_LOADER_TIMEOUT_MS
#define APPMENU_LOADER_TIMEOUT_MS 500
#endif

static struct {
	gboolean  loaded;
	gboolean  armed;
	gint64    deadline_us;
	GModule  *backend_mod;
	void     *self_dl_handle;
} L = {0};

static gboolean try_activate(void);

/*
static void pin_self(void)
{
	if (L.self_dl_handle)
		return;

	Dl_info self = {0};
	if (!dladdr((const void *)&g_io_module_load, &self) || !self.dli_fname) {
		g_warning("appmenu loader: could not locate own DSO to pin");
		return;
	}

	// Pin mapping and promote symbols to RTLD_GLOBAL
	L.self_dl_handle = dlopen(self.dli_fname, RTLD_LAZY | RTLD_GLOBAL);
	if (!L.self_dl_handle)
		g_warning("appmenu loader: dlopen(self) failed: %s", dlerror());
}

static gpointer deadline_thread(gpointer data)
{
	(void)data;

	gint64 remain;
	while ((remain = L.deadline_us - g_get_monotonic_time()) > 0)
		g_usleep((gulong)remain);

	if (!try_activate()) {
		void *h = L.self_dl_handle;
		L.self_dl_handle = NULL;
		if (h) {
			pthread_key_t key;
			if (pthread_key_create(&key, (void (*)(void *))dlclose) == 0)
				pthread_setspecific(key, h);
		}
	}

	return NULL;
}

static void arm_deadline_worker(void)
{
	if (L.armed || L.loaded)
		return;

	pin_self();
	L.deadline_us = g_get_monotonic_time() + (gint64)APPMENU_LOADER_TIMEOUT_MS * 1000;
	L.armed = TRUE;

	GError *err = NULL;
	GThread *t = g_thread_try_new("appmenu-loader", deadline_thread, NULL, &err);
	if (!t) {
		g_warning("appmenu loader: thread failed: %s", err ? err->message : "unknown");
		g_clear_error(&err);
		L.armed = FALSE;
		return;
	}
	g_thread_unref(t);
}
*/

static uint32_t get_gtk_version(void)
{
	if (dlsym(RTLD_DEFAULT, "gtk_get_major_version") == NULL)
		return 0;

	/* Removed in GTK 3 */
	if (dlsym(RTLD_DEFAULT, "gtk_progress_get_type") != NULL)
		return 2;

	/* Removed in GTK 4 */
	if (dlsym(RTLD_DEFAULT, "gtk_container_add") != NULL)
		return 3;

	/* Deprecated in GTK 4.10, scheduled for removal in GTK 5 */
	if (dlsym(RTLD_DEFAULT, "gtk_show_uri") != NULL)
		return 4;

	return 5;
}

static gboolean try_open_backend(const char *path)
{
	/* Eager binding (0) is mandatory for GTK4 immodule/printbackend loading context */
	GModule *mod = g_module_open(path, 0);
	if (!mod) {
		g_warning("appmenu loader: cannot open %s: %s", path, g_module_error());
		return FALSE;
	}

	void (*gtk_init_fn)(void) = NULL;
	if (g_module_symbol(mod, "gtk_module_init", (gpointer *)&gtk_init_fn)) {
		gtk_init_fn();
		L.backend_mod = mod;
		return TRUE;
	}

	g_module_close(mod);
	return FALSE;
}

static gboolean name_matches_major(const char *fname, guint major)
{
	if (!g_str_has_suffix(fname, ".so"))
		return FALSE;

	const char *base = g_str_has_prefix(fname, "lib") ? fname + 3 : fname;
	g_autofree gchar *a = g_strdup_printf("appmenu-gtk-module%u.so", major);
	g_autofree gchar *b = g_strdup_printf("appmenu-gtk%u-module.so", major);
	return g_strcmp0(base, a) == 0 || g_strcmp0(base, b) == 0;
}

static gboolean scan_dir(const char *dir, guint major)
{
	g_autoptr(GDir) d = g_dir_open(dir, 0, NULL);
	if (!d)
		return FALSE;

	const char *name;
	while ((name = g_dir_read_name(d)) != NULL) {
		if (!name_matches_major(name, major))
			continue;
		g_autofree gchar *path = g_build_filename(dir, name, NULL);
		if (try_open_backend(path))
			return TRUE;
	}
	return FALSE;
}

static gboolean load_backend(guint major)
{
	const char *override = g_getenv("MENU_LOADER_FORCE_BACKEND");
	if (override && *override)
		return try_open_backend(override);

	GKeyFile *cfg = appmenu_settings_get();
	g_auto(GStrv) subs = g_key_file_get_string_list(cfg, APPMENU_LOADER_CONFIG,
	                                                APPMENU_LOADER_BACKEND_SUBPATH, NULL, NULL);
	if (!subs)
		return FALSE;

	g_autofree gchar *self_dir = NULL;
	Dl_info self = {0};
	if (dladdr((const void *)&g_io_module_load, &self) && self.dli_fname)
		self_dir = g_path_get_dirname(self.dli_fname);

	g_autofree gchar *maj_str = g_strdup_printf("%u", major);

	for (gsize i = 0; subs[i] != NULL; i++) {
		g_auto(GStrv) parts = g_strsplit(subs[i], "+", -1);
		g_autofree gchar *rel = g_strjoinv(maj_str, parts);

		if (g_path_is_absolute(rel)) {
			if (scan_dir(rel, major))
				return TRUE;
			continue;
		}

		if (self_dir) {
			g_autofree gchar *rel_dir = g_build_filename(self_dir, rel, NULL);
			if (scan_dir(rel_dir, major))
				return TRUE;
		}

#ifdef APPMENU_PREFIX
		g_autofree gchar *sys_dir = g_path_is_absolute(APPMENU_LIBDIR)
			? g_build_filename(APPMENU_LIBDIR, rel, NULL)
			: g_build_filename(APPMENU_PREFIX, APPMENU_LIBDIR, rel, NULL);
		if (scan_dir(sys_dir, major))
			return TRUE;
#endif
	}
	return FALSE;
}

static gboolean try_activate(void)
{
	if (L.loaded)
		return TRUE;

	guint major = get_gtk_version();
	if (!major)
		return FALSE;

	if (load_backend(major)) {
		L.loaded = TRUE;
		return TRUE;
	}
	return FALSE;
}

G_MODULE_EXPORT void g_io_module_load(G_GNUC_UNUSED GIOModule *module)
{
	if (is_blacklisted(g_get_prgname()))
		return;

	if (!try_activate())
		g_warning("You should use loader only in GTK applications, it should load on immodule phase\n");
	/* arm_deadline_worker();*/
}

G_MODULE_EXPORT void g_io_module_unload(G_GNUC_UNUSED GIOModule *module)
{
}

G_MODULE_EXPORT char **g_io_module_query(void)
{
	static const char *const eps[] = {
		/*		G_VFS_EXTENSION_POINT_NAME,
		G_SETTINGS_BACKEND_EXTENSION_POINT_NAME, */
		GTK_IM_MODULE_EXTENSION_POINT_NAME,
		GTK_MEDIA_FILE_EXTENSION_POINT_NAME,
		GTK_PRINT_BACKEND_EXTENSION_POINT_NAME,
		NULL
	};
	return g_strdupv((char **)eps);
}
