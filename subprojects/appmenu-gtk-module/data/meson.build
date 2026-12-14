sysconf_xdg_dir = join_paths(get_option('sysconfdir'), 'xdg')


default = configuration_data()
default.set('PROJECT_NAME', meson.project_name())
default.set('APPMENU_LIBDIR', prefix / get_option('libdir'))
default_conf = configure_file(
    input: 'default.conf.in',
    output: 'default.conf',
    configuration: conf_data,
    install: true,
    install_dir: join_paths(sysconf_xdg_dir, meson.project_name())
)

systemd = dependency('systemd', required: false)

if systemd.found()
    userunitdir = systemd.get_variable(pkgconfig:'systemduserunitdir')
    configure_file(
        input: 'appmenu-gtk-module.service.in',
        output: 'appmenu-gtk-module.service',
        install_dir: userunitdir,
        configuration: {'CMAKE_INSTALL_FULL_BINDIR': join_paths(prefix,get_option('bindir'))}
    )
endif
