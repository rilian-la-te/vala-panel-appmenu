// SPDX-License-Identifier: LGPL-3.0-or-later

namespace Xcb {
	[CCode (cheader_filename = "xcb-aux.h", cname = "XcbAux")]
	[Compact]
	internal class Aux {
		[CCode (has_construct_function = false, cname = "vala_panel_xcb_aux_connect")]
		internal static unowned Aux? connect();

		[CCode (cname = "vala_panel_xcb_aux_unref")]
		internal void unref();

		[CCode (cname = "vala_panel_xcb_aux_get_utf8_prop")]
		internal string? get_utf8_prop(uint window, string prop);

		[CCode (cname = "vala_panel_xcb_aux_get_active_window")]
		internal uint get_active_window();

		[CCode (cname = "vala_panel_xcb_aux_get_transient_for")]
		internal uint get_transient_for(uint window);

		[CCode (cname = "vala_panel_xcb_aux_get_parent")]
		internal uint get_parent(uint window);

		[CCode (cname = "vala_panel_xcb_aux_get_name")]
		internal string? get_name(uint window);

		[CCode (cname = "vala_panel_xcb_aux_get_pid")]
		internal int64 get_pid(uint window);

		[CCode (cname = "vala_panel_xcb_aux_get_wm_class")]
		internal void get_wm_class(uint window, out string? instance, out string? group);

		[CCode (cname = "vala_panel_xcb_aux_is_desktop_window")]
		internal bool is_desktop_window(uint window);

		[CCode (cname = "vala_panel_xcb_aux_match_app", instance_pos = 1.5)]
		internal unowned GLib.DesktopAppInfo? match_app(ValaPanel.Matcher matcher, uint window, out string? wmclass, out string? instance);

		[CCode (cname = "vala_panel_xcb_aux_add_listener")]
		internal void add_listener(GLib.Object listener);

		[CCode (cname = "vala_panel_xcb_aux_remove_listener")]
		internal static void remove_listener(GLib.Object? listener);

		[CCode (cname = "vala_panel_xcb_aux_watch_root")]
		internal void watch_root();
	}

	[CCode (cname = "is_applicable")]
	internal bool is_applicable();
}