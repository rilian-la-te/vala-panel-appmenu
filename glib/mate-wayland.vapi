[CCode (cheader_filename = "mate-wayland.h")]
namespace MateWayland {
    [CCode (cname = "AppmenuMateChanged")]
    internal delegate void Changed (bool active, string? app_id, string? title, uint pid, string? service_name,
                                    string? object_path);

    [CCode (cname = "appmenu_mate_wayland_available")]
    internal bool available ();

    [CCode (cname = "appmenu_mate_wayland_start")]
    internal bool start (Changed changed);

    [CCode (cname = "appmenu_mate_wayland_stop")]
    internal void stop ();
}
