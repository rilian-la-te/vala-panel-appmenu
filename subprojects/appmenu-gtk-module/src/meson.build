module_sources = files(
    'appmenu-gtk-module.c',
    'hijack-menu.c',
    'hijack-menu.h',
)

common_gtk_sources = files(
    'hijack-window.c',
    'hijack-window.h',
    'menu-shell-data.c',
    'menu-shell-data.h',
    'window-data.c',
    'window-data.h',
    'window-data-priv.h',
    'platform.c',
    'platform.h',
    'support.c',
    'support.h',
)

config_sources = files(
    'blacklist.c',
    'blacklist.h',
    'settings.c',
    'settings.h',
)
module_sources += config_sources
module_sources += common_gtk_sources

conf_data = configuration_data()
conf_data.set('PROJECT_NAME', meson.project_name())
conf_data.set('APPMENU_LIBDIR', prefix / get_option('libdir'))
appmenu_config_h = configure_file(
    input: 'consts.h.in',
    output: 'consts.h',
    configuration: conf_data
)
module_sources += appmenu_config_h
appmenu_inc = include_directories('.')

x11_sources = files(
    'platform-x11.c'
)

if wayland_requested
    gtk_shell_sources = files('platform-gtk-shell.c')
    kwin_sources = files('platform-kwin.c')
else
    gtk_shell_sources = []
    kwin_sources = []
endif

if build_gtk2
    subdir('gtk-2.0')
endif

if build_gtk3
    subdir('gtk-3.0')
endif

if build_gtk4
    subdir('gtk-4.0')
endif
