/*
 * vala-panel-appmenu
 * Copyright (C) 2018 Konstantin Pugin <ria.freelander@gmail.com>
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

namespace Appmenu
{
    internal const string DBUS_DEFAULT_PATH = "/org/freedesktop/DBus";
    internal const string DBUS_DEFAULT_NAME= "org.freedesktop.DBus";
    [DBus (name = "org.freedesktop.DBus")]
    internal interface DBusMain : DBusProxy
    {
        [DBus (name = "GetConnectionUnixProcessID")]
        public abstract uint get_connection_unix_process_id(string id) throws Error;
        public abstract int start_service_by_name(string service, int flags) throws Error;
        public abstract string[] list_activatable_names() throws Error;
    }
    internal class DBusAppMenu : Helper
    {
        private const string UNITY_QUICKLISTS_KEY = "X-Ayatana-Desktop-Shortcuts";
        private const string UNITY_QUICKLISTS_SHORTCUT_GROUP_NAME = "%s Shortcut Group";
        private const string UNITY_QUICKLISTS_TARGET_KEY = "TargetEnvironment";
        private const string UNITY_QUICKLISTS_TARGET_VALUE = "Unity";


        private static WeakRef shared_dbus;
        private DBusMain? dbus = null;
        private DesktopAppInfo? info = null;
        private Posix.pid_t pid = 0;
        private GLib.AppLaunchContext ctx;
        private GLib.Menu all_menu = new GLib.Menu();

        private static DBusMain? get_dbus () {
            var proxy = (DBusMain?) shared_dbus.get ();
            if (proxy == null) {
                try {
                    proxy = Bus.get_proxy_sync (BusType.SESSION, DBUS_DEFAULT_NAME, DBUS_DEFAULT_PATH);
                    shared_dbus.set (proxy);
                } catch (Error e) {
                    debug ("%s\n", e.message);
                }
            }
            return proxy;
        }
        private const GLib.ActionEntry[] entries =
        {
            {"new", activate_new, null, null, null},
            {"activate-action", activate_action, "s", null, null},
            {"activate-unity-desktop-shortcut",activate_unity,"s",null,null},
            {"quit", activate_quit, null, null, null},
        };
        construct
        {
            this.dbus = get_dbus();
        }
        public DBusAppMenu.with_connection(GLib.AppLaunchContext ctx, string? name, string? connection, DesktopAppInfo? info) {
            Posix.pid_t tmp_pid = 0;
            var proxy = get_dbus();
            if (connection != null && proxy != null) {
                try {
                    tmp_pid = (Posix.pid_t) proxy.get_connection_unix_process_id (connection);
                } catch (Error e) {
                    debug ("%s\n", e.message);
                }
            }
            this(ctx, name, tmp_pid, info);
        }
        public DBusAppMenu(GLib.AppLaunchContext ctx, string? name, Posix.pid_t pid, DesktopAppInfo? info)
        {
            var configurator = new SimpleActionGroup();
            configurator.add_action_entries(entries,this);
            GLib.MenuModel menu;
            this.pid = pid;
            this.ctx = ctx;
            try {
                var file = GLib.resources_lookup_data("/org/vala-panel/appmenu/appmenu-stub.ui", GLib.ResourceLookupFlags.NONE);
                menu = DBusMenu.parse_one((string) file.get_data(), Config.GETTEXT_PACKAGE);
            } catch (Error e) {
                assert_not_reached();
            }
            if(pid <= 0)
                (configurator.lookup_action("quit") as SimpleAction).set_enabled(false);
            if (info != null)
            {
                this.info = info;
                GLib.MenuItem item = DBusMenu.parsed_find_item_by_id(menu, "desktop-actions");
                GLib.Menu section = item.get_link(GLib.Menu.LINK_SECTION) as GLib.Menu;
                foreach(unowned string action in info.list_actions())
                    section.append(info.get_action_name(action),"conf.activate-action('%s')".printf(action));
                section.freeze();
                try{
                    item = DBusMenu.parsed_find_item_by_id(menu, "unity-actions");
                    section = item.get_link(GLib.Menu.LINK_SECTION) as GLib.Menu;
                    var keyfile = new KeyFile();
                    keyfile.load_from_file(info.get_filename(),KeyFileFlags.NONE);
                    var unity_list = keyfile.get_string_list(KeyFileDesktop.GROUP,UNITY_QUICKLISTS_KEY);
                    foreach(unowned string action in unity_list)
                    {
                        var action_name = keyfile.get_locale_string(UNITY_QUICKLISTS_SHORTCUT_GROUP_NAME.printf(action),KeyFileDesktop.KEY_NAME);
                        section.append(action_name,"conf.activate-unity-desktop-shortcut('%s')".printf(action));
                    }
                    section.freeze();
                } catch (Error e) {
                    debug("%s\n",e.message);
                }
            }
            else if (pid <= 0)
            {
                (configurator.lookup_action("new") as SimpleAction).set_enabled(false);
            }
            string res_name = name ?? _("Application");
            if (name.length >= 28)
                res_name = name[0:25]+"...";
            all_menu.append_submenu(res_name,menu);
            all_menu.freeze();
            this.menu = all_menu;
            this.actions.insert("conf", configurator);
            this.content_updated();
        }
        private void activate_new(GLib.SimpleAction action, Variant? param)
        {
            if (info != null)
            {
                MenuMaker.launch_with_context(info,new List<string>(),ctx);
            }
            else if (pid > 0)
            {
                //FIXME: Now using only first part, not parameters
                try {
                    string str = "/proc/%u/cmdline".printf(this.pid);
                    string exec = Launcher.posix_get_cmdline_string(str);
                    var appinfo  = AppInfo.create_from_commandline(exec,null,0) as DesktopAppInfo;
                    MenuMaker.launch_with_context(appinfo,new List<string>(),ctx);
                } catch (Error e) {
                    stderr.printf("%s\n",e.message);
                }
            }
        }
        private void activate_quit(GLib.SimpleAction action, Variant? param)
        {
            Posix.kill(this.pid, Posix.Signal.QUIT);
        }
        private void activate_action(GLib.SimpleAction action, Variant? param)
        {
            var action_name = param.get_string();
            info.launch_action(action_name,ctx);
        }
        private void activate_unity(GLib.SimpleAction action, Variant? param)
        {
            unowned string action_name = param.get_string();
            try {
                var keyfile = new KeyFile();
                keyfile.load_from_file(info.get_filename(),KeyFileFlags.NONE);
                var exec = keyfile.get_string(UNITY_QUICKLISTS_SHORTCUT_GROUP_NAME.printf(action_name),KeyFileDesktop.KEY_EXEC);
                var appinfo  = AppInfo.create_from_commandline(exec,null,0) as DesktopAppInfo;
                MenuMaker.launch_with_context(appinfo,new List<string>(),ctx);
            } catch (Error e) {
                stderr.printf("%s\n",e.message);
            }
        }
    }
}
