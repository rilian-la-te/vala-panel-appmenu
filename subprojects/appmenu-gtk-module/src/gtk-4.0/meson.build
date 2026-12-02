libdir = gtk4.get_variable(pkgconfig: 'libdir')
gtk_bin_ver = gtk4.get_variable(pkgconfig: 'gtk_binary_version')
gtk_host = gtk4.get_variable(pkgconfig: 'gtk_host')
immoduledir = join_paths(libdir, 'gtk-4.0', gtk_bin_ver, gtk_host, 'immodules')

loader_mod = shared_module(
    'appmenu-loader', files('loader.c'), config_sources,
    dependencies: giounix,
    include_directories: appmenu_inc,
    install: true,
    install_dir: immoduledir
)


gtk4_module = shared_module(
    'appmenu-gtk4-module', config_sources, common_gtk_sources,
    dependencies: [gtk4, wayland_dep, importer_dep],
    include_directories: appmenu_inc,
    install: true,
    install_dir: join_paths(gtk4.get_variable(pkgconfig:'libdir'), meson.project_name())
)