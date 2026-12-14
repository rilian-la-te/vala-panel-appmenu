libdir = gtk4.get_variable(pkgconfig: 'libdir')
gtk_bin_ver = gtk4.get_variable(pkgconfig: 'gtk_binary_version')
immoduledir = join_paths(libdir, 'gtk-4.0', gtk_bin_ver, 'immodules')

gtk4_parser_inc = include_directories('.')
gtk4_action_group_sources = files(
    'appmenu-gtk-action-group.c',
    'appmenu-gtk-menu-shell.c'
)

gtk4_module_sources = files(
    'hijack-menu.c',
    'appmenu-gtk-module.c'
)

loader_mod = shared_module(
    'appmenu-loader', files('loader.c'), config_sources,
    dependencies: giounix,
    include_directories: appmenu_inc,
    install: true,
    install_dir: immoduledir
)

gtk4_parser_lib = static_library(
    'appmenu-gtk4-parser', gtk4_action_group_sources,
    dependencies: gtk4
)


gtk4_module = shared_module(
    'appmenu-gtk4-module', config_sources, common_gtk_sources, gtk4_module_sources, kwin_sources,
    dependencies: [gtk4, wayland_dep, importer_dep],
    include_directories: [appmenu_inc, gtk4_parser_inc],
    link_with: gtk4_parser_lib,
    install: true,
    install_dir: join_paths(gtk4.get_variable(pkgconfig:'libdir'), meson.project_name())
)

gtk4_parser_dep = declare_dependency(
    include_directories: gtk4_parser_inc,
    link_with: gtk4_parser_lib,
    dependencies: gtk4
)