// SPDX-License-Identifier: LGPL-3.0-or-later

#include <string.h>
#include <wayland-client.h>

#include "mate-appmenu-v1-client-protocol.h"
#include "mate-wayland.h"

typedef struct
{
	GSource source;
	gpointer fd_tag;
	struct wl_display *display;
	gboolean reading;
} WaylandSource;

static struct wl_display *display;
static gboolean own_display;
static GSource *display_source;
static struct mate_appmenu_manager_v1 *manager;
static AppmenuMateChanged changed_cb;
static gpointer changed_data;

static void active_window(void *data, struct mate_appmenu_manager_v1 *m, const char *app_id,
                          const char *title, uint32_t pid, const char *service_name,
                          const char *object_path)
{
	if (changed_cb)
		changed_cb(TRUE, app_id, title, pid, service_name, object_path, changed_data);
}

static void no_active_window(void *data, struct mate_appmenu_manager_v1 *m)
{
	if (changed_cb)
		changed_cb(FALSE, NULL, NULL, 0, NULL, NULL, changed_data);
}

static const struct mate_appmenu_manager_v1_listener manager_listener = {
	active_window,
	no_active_window,
};

static void registry_global(void *data, struct wl_registry *registry, uint32_t name,
                            const char *interface, uint32_t version)
{
	gboolean *found = data;

	if (strcmp(interface, mate_appmenu_manager_v1_interface.name) != 0)
		return;
	*found = TRUE;
	if (changed_cb && !manager)
	{
		manager = wl_registry_bind(registry, name, &mate_appmenu_manager_v1_interface, 1);
		mate_appmenu_manager_v1_add_listener(manager, &manager_listener, NULL);
	}
}

static void registry_global_remove(void *data, struct wl_registry *registry, uint32_t name)
{
}

static const struct wl_registry_listener registry_listener = {
	registry_global,
	registry_global_remove,
};

static gboolean source_prepare(GSource *source, gint *timeout)
{
	WaylandSource *ws = (WaylandSource *)source;

	*timeout = -1;
	if (ws->reading)
		return FALSE;
	if (wl_display_prepare_read(ws->display) != 0)
		return TRUE;
	ws->reading = TRUE;
	wl_display_flush(ws->display);
	return FALSE;
}

static gboolean source_check(GSource *source)
{
	WaylandSource *ws    = (WaylandSource *)source;
	GIOCondition revents = g_source_query_unix_fd(source, ws->fd_tag);

	if (!ws->reading)
		return FALSE;
	ws->reading = FALSE;
	if (revents & G_IO_IN)
	{
		wl_display_read_events(ws->display);
		return TRUE;
	}
	wl_display_cancel_read(ws->display);
	return (revents & (G_IO_ERR | G_IO_HUP)) != 0;
}

static gboolean source_dispatch(GSource *source, GSourceFunc callback, gpointer data)
{
	WaylandSource *ws    = (WaylandSource *)source;
	GIOCondition revents = g_source_query_unix_fd(source, ws->fd_tag);

	if (wl_display_dispatch_pending(ws->display) < 0 || (revents & (G_IO_ERR | G_IO_HUP)))
		return G_SOURCE_REMOVE;
	return G_SOURCE_CONTINUE;
}

static void source_finalize(GSource *source)
{
	WaylandSource *ws = (WaylandSource *)source;

	if (ws->reading)
		wl_display_cancel_read(ws->display);
	ws->reading = FALSE;
}

static GSourceFuncs source_funcs = {
	source_prepare, source_check, source_dispatch, source_finalize, NULL, NULL,
};

static void attach_source(void)
{
	WaylandSource *ws;

	if (display_source || !own_display)
		return;
	display_source = g_source_new(&source_funcs, sizeof(WaylandSource));
	ws             = (WaylandSource *)display_source;
	ws->display    = display;
	ws->fd_tag     = g_source_add_unix_fd(display_source, wl_display_get_fd(display),
	                                      G_IO_IN | G_IO_ERR | G_IO_HUP);
	g_source_set_name(display_source, "appmenu mate wayland");
	g_source_attach(display_source, NULL);
}

static void close_display(void)
{
	if (display_source)
	{
		g_source_destroy(display_source);
		g_source_unref(display_source);
		display_source = NULL;
	}
	if (own_display && display)
		wl_display_disconnect(display);
	display     = NULL;
	own_display = FALSE;
}

static gboolean open_display(void)
{
	if (display)
		return TRUE;
	if (appmenu_wayland_display)
	{
		display     = appmenu_wayland_display;
		own_display = FALSE;
		return TRUE;
	}
	display     = wl_display_connect(NULL);
	own_display = display != NULL;
	return display != NULL;
}

static gboolean scan(void)
{
	struct wl_display *wrapper;
	struct wl_event_queue *queue;
	struct wl_registry *registry;
	gboolean found = FALSE;

	if (!open_display())
		return FALSE;
	queue   = wl_display_create_queue(display);
	wrapper = wl_proxy_create_wrapper(display);
	wl_proxy_set_queue((struct wl_proxy *)wrapper, queue);
	registry = wl_display_get_registry(wrapper);
	wl_registry_add_listener(registry, &registry_listener, &found);
	wl_display_roundtrip_queue(display, queue);
	if (manager)
		wl_proxy_set_queue((struct wl_proxy *)manager, NULL);
	wl_registry_destroy(registry);
	wl_proxy_wrapper_destroy(wrapper);
	wl_event_queue_destroy(queue);
	return found;
}

gboolean appmenu_mate_wayland_available(void)
{
	gboolean found;

	if (manager)
		return TRUE;
	found = scan();
	if (!found)
		close_display();
	return found;
}

gboolean appmenu_mate_wayland_start(AppmenuMateChanged changed, gpointer data)
{
	if (manager)
		return TRUE;
	changed_cb   = changed;
	changed_data = data;
	if (!scan() || !manager)
	{
		changed_cb   = NULL;
		changed_data = NULL;
		close_display();
		return FALSE;
	}
	attach_source();
	wl_display_flush(display);
	return TRUE;
}

void appmenu_mate_wayland_stop(void)
{
	changed_cb   = NULL;
	changed_data = NULL;
	if (manager)
	{
		mate_appmenu_manager_v1_destroy(manager);
		manager = NULL;
		if (display)
			wl_display_flush(display);
	}
	close_display();
}
