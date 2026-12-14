gtk3_module = shared_module(
    'appmenu-gtk-module', module_sources, x11_sources, gtk_shell_sources, kwin_sources,
    dependencies: [gtk3_parser_dep, wayland_dep, importer_dep],
    include_directories: appmenu_inc,
    install: true,
    install_dir: join_paths(gtk3.get_variable(pkgconfig:'libdir'),'gtk-3.0','modules')
)
