/*
 * vala-panel
 * Copyright (C) 2016 Konstantin Pugin <ria.freelander@gmail.com>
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
 */

using GLib;

[CCode (cprefix="")]
namespace Launcher
{
    [CCode (cheader_filename="launcher.h",cname="menu_launch_id")]
    internal static void activate_menu_launch_id(SimpleAction? action, Variant? param, void* user_data);
    [CCode (cheader_filename="launcher.h",cname="menu_launch_uri")]
    internal static void activate_menu_launch_uri(SimpleAction? action, Variant? param, void* user_data);
    [CCode (cheader_filename="launcher.h",cname="menu_launch_command")]
    internal static void activate_menu_launch_command(SimpleAction? action, Variant? param, void* user_data);
    [CCode (cname="posix_get_cmdline_string",cheader_filename="launcher.h")]
    internal static string? posix_get_cmdline_string(string filename);
}
[CCode (cprefix="")]
namespace MenuMaker
{
    [CCode (cheader_filename="launcher.h",cname="vala_panel_launch_with_context")]
    internal static bool launch_with_context(DesktopAppInfo info, GLib.List<string>? uris, GLib.AppLaunchContext? cxt);
    [CCode (cheader_filename="launcher.h",cname="vala_panel_get_default_for_uri")]
    internal static AppInfo get_default_for_uri(string uri);
}

[CCode(cheader_filename="matcher.h")]
internal class ValaPanel.Matcher : GLib.Object
{
    [CCode (has_construct_function = false)]
    private Matcher();
    internal static Matcher @get();
    internal unowned GLib.DesktopAppInfo match_arbitrary(string class, string group, string gtk_id, int pid);
}

[CCode(cheader_filename="helper.h")]
internal enum Appmenu.ModelType
{
    NONE,
    STUB,
    DESKTOP,
    MENUMODEL,
    DBUSMENU
}

[CCode(cheader_filename="helper.h", type_id = "appmenu_helper_get_type()")]
internal abstract class Appmenu.Helper: Object
{
    protected static GLib.MenuModel create_model(GLib.MenuModel? appmenu, GLib.MenuModel? menubar);
    protected static void merge_actions(GLib.HashTable<unowned string, GLib.ActionGroup> src, GLib.HashTable<unowned string, GLib.ActionGroup> dst);
    [CCode (has_construct_function = false)]
    protected Helper();
    internal GLib.MenuModel menu;
    internal GLib.HashTable<unowned string, GLib.ActionGroup> actions;
    internal signal void content_updated();
}

[CCode(cheader_filename="registrar.h", type_id = "appmenu_registrar_get_type()")]
internal class Appmenu.Registrar: Object
{
    [CCode (has_construct_function = false)]
    internal Registrar();
    internal void get_menu_for_window(uint window, out string name, out ObjectPath path);
    internal signal void registrar_changed(bool have_registrar);
    internal signal void window_registered(uint window_id, string service, ObjectPath path);
    internal signal void window_unregistered(uint window_id);
}
[CCode (cheader_filename="provider.h",has_target = false, cname="GlobalMenuTitleFilter")]
internal delegate string? Appmenu.TitleFilter(int64 pid, string? class_name, string? window_name);
[CCode(cheader_filename="backend.h", type_id = "appmenu_backend_get_type()")]
internal abstract class Appmenu.Backend: Object
{
    protected ModelType type;
    protected static Registrar proxy;
    internal Helper? helper;
    internal static TitleFilter? title_filter;
    [CCode (has_construct_function = false)]
    protected Backend();
    internal signal void active_model_changed();
    protected abstract void update_helper();
}