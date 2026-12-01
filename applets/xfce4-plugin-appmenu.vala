/*
 * vala-panel-appmenu
 * Copyright (C) 2015 Konstantin Pugin <ria.freelander@gmail.com>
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
using Gtk;
using Appmenu;
using Xfce;

public class AppmenuPlugin : Xfce.PanelPlugin {

    public override void @construct() {
        GLib.Intl.setlocale(LocaleCategory.CTYPE,"");
        GLib.Intl.bindtextdomain(Config.GETTEXT_PACKAGE,Config.LOCALE_DIR);
        GLib.Intl.bind_textdomain_codeset(Config.GETTEXT_PACKAGE,"UTF-8");
        GLib.Intl.textdomain(Config.GETTEXT_PACKAGE);
        var layout = new MenuWidget();
        layout.menu_provider.set_title_filter(xfce_title_filter);
        widget = layout;
        add(widget);
        add_action_widget(widget);
        try{
            Xfconf.init();
            unowned Xfconf.Channel xsettings = Xfconf.Channel.get("xsettings");
            xsettings_menubar_owned = xsettings.has_property("/Gtk/ShellShowsMenubar");
            xsettings_appmenu_owned = xsettings.has_property("/Gtk/ShellShowsAppmenu");
            xsettings.set_bool("/Gtk/ShellShowsMenubar",true);
            xsettings.set_bool("/Gtk/ShellShowsAppmenu",true);
            channel = this.get_channel();
            Xfconf.Property.bind(channel,this.get_property_base()+"/"+Key.COMPACT_MODE,typeof(bool),widget,Key.COMPACT_MODE);
            Xfconf.Property.bind(channel,this.get_property_base()+"/"+Key.BOLD_APPLICATION_NAME,typeof(bool),widget,Key.BOLD_APPLICATION_NAME);
            Xfconf.Property.bind(channel,this.get_property_base()+"/"+"expand",typeof(bool),this,"expand");
            GLib.Idle.add(() => {
                bool expand_state = this.expand;
                this.expand = !expand_state;
                this.expand = expand_state;
                return GLib.Source.REMOVE;
            });
            this.menu_show_configure();
        } catch (Xfconf.Error e) {
            stderr.printf("Xfconf init failed. Configuration will not be saved.\n");
        }
        this.shrink = true;
        widget.show();
    }
    public override void configure_plugin()
    {
        var dlg = new Gtk.Dialog.with_buttons( _("Configure AppMenu"), this.get_toplevel() as Window,
                                              DialogFlags.DESTROY_WITH_PARENT,
                                              null );
        Gtk.Box dlg_vbox = dlg.get_content_area() as Gtk.Box;
        var entry = new CheckButton.with_label(_("Use Compact mode (all menus in application menu)"));
        widget.bind_property(Key.COMPACT_MODE, entry, "active", BindingFlags.BIDIRECTIONAL | BindingFlags.SYNC_CREATE);
        dlg_vbox.pack_start(entry,false,false,2);
        entry.show();
        entry = new CheckButton.with_label(_("Use bold application name"));
        widget.bind_property(Key.BOLD_APPLICATION_NAME, entry, "active", BindingFlags.BIDIRECTIONAL | BindingFlags.SYNC_CREATE);
        dlg_vbox.pack_start(entry,false,false,2);
        entry.show();
        entry = new CheckButton.with_label(_("Expand plugin on panel"));
        this.bind_property("expand", entry, "active", BindingFlags.BIDIRECTIONAL | BindingFlags.SYNC_CREATE);
        dlg_vbox.pack_start(entry,false,false,2);
        entry.show();
        dlg.show();
        dlg.present();
        dlg.unmap.connect(()=>{
            dlg.destroy();
        });
    }
    protected override void get_preferred_height(out int minimum_height, out int natural_height)
    {
        widget.get_preferred_height(null, out minimum_height);
        natural_height = minimum_height;
    }
    protected override void get_preferred_width(out int minimum_height, out int natural_height)
    {
        widget.get_preferred_width(null, out minimum_height);
        natural_height = minimum_height;
    }
    private static string? xfce_title_filter(int64 pid, string? class_name, string? window_name)
    {
        if (class_name == "xfce4-panel")
        {
            if (window_name != null && window_name != "" && window_name != "xfce4-panel")
                return window_name;
            return null;
        }
        if (pid <= 0)
            return null;
        uint8[] data;
        try
        {
            FileUtils.get_data("/proc/" + pid.to_string() + "/cmdline", out data);
        }
        catch (FileError e)
        {
            return null;
        }
        for (int i = 0; i < data.length; i++)
        {
            if (data[i] == 0)
                data[i] = (uint8) '\n';
        }
        string[] args = ((string) data).split("\n");
        if (args.length < 6 || !Path.get_basename(args[0]).has_prefix("wrapper-"))
            return null;
        if (args[5] == "")
            return null;
        return args[5];
    }
    private Xfconf.Channel channel;
    private unowned MenuWidget widget;
    private bool xsettings_menubar_owned;
    private bool xsettings_appmenu_owned;

    ~AppmenuPlugin() {
        try{
            if (xsettings_menubar_owned || xsettings_appmenu_owned) {
                unowned Xfconf.Channel xsettings = Xfconf.Channel.get("xsettings");
                if (xsettings_menubar_owned)
                    xsettings.reset_property("/Gtk/ShellShowsMenubar",false);
                if (xsettings_appmenu_owned)
                    xsettings.reset_property("/Gtk/ShellShowsAppmenu",false);
            }
        } catch (Xfconf.Error e) {
        }
        Xfconf.Property.unbind_all(this);
        Xfconf.shutdown();
    }
}

[ModuleInit]
public Type xfce_panel_module_init (TypeModule module) {
    return typeof (AppmenuPlugin);
}

public bool xfce_panel_module_preinit (string[] args) {
    Gdk.disable_multidevice();
    return true;
}
