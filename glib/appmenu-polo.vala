/*
 * appmenu-mate.vala
 */

using GLib;

namespace Appmenu
{
    internal class BackendPolo : Backend
    {
        private ValaPanel.Matcher matcher;
        private string app_id = "";
        private string title = "";
        private uint pid = 0;
        private string? service_name = null;
        private string? object_path = null;

        public static BackendPolo get_backend()
        {
            return new BackendPolo();
        }

        public static bool is_applicable()
        {
            return MateWayland.available();
        }

        construct
        {
            matcher = ValaPanel.Matcher.get();
            MateWayland.start(on_changed);
        }

        ~BackendPolo()
        {
            MateWayland.stop();
        }

        private void on_changed(bool active, string? app_id, string? title, uint pid,
                                string? service_name, string? object_path)
        {
            this.app_id = app_id ?? "";
            this.title = title ?? "";
            this.pid = pid;
            this.service_name = service_name;
            this.object_path = object_path;
            if (!active)
                type = ModelType.DESKTOP;
            else if (service_name != null && object_path != null)
                type = ModelType.DBUSMENU;
            else
                type = ModelType.STUB;
            update_helper();
            active_model_changed();
        }

        public override void update_helper()
        {
            var ctx = new GLib.AppLaunchContext();
            helper = null;

            if (type == ModelType.DESKTOP) {
                helper = new DesktopHelper(ctx);
            } else if (type == ModelType.DBUSMENU || type == ModelType.STUB) {
                DesktopAppInfo? app = app_id != "" ? matcher.match_arbitrary(title, app_id, app_id, (int) pid) : null;
                string name = app != null ? app.get_name() : (app_id != "" ? app_id : title);
                if (type == ModelType.DBUSMENU)
                    helper = new DBusMenuHelper(ctx, service_name, (ObjectPath) object_path, name, app);
                else
                    helper = new DBusAppMenu(ctx, name, (Posix.pid_t) pid, app);
            }
            if (helper != null)
                helper.content_updated.connect(() => {
                    active_model_changed();
                });
        }
    }
}
