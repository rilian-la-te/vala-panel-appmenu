vp_applets_libdir = vp.get_variable(pkgconfig:'applets_dir')
vp_sources = files('valapanel-plugin-appmenu.vala')
vpp = shared_module('appmenu', vp_sources, config, vala_config,
                dependencies: [appmenu_dep, widget_dep, vp],
                install: true,
                include_directories: config_inc,
                install_dir: vp_applets_libdir
              )

mate_applet_libdir = join_paths(mp.get_variable(pkgconfig:'libdir'),'mate-panel')
mp_sources = files('mate-plugin-appmenu.vala')
gdk_wayland = dependency('gtk+-wayland-3.0', required: false)
mpp = shared_module('appmenu-mate', mp_sources, config, vala_config,
                dependencies: [appmenu_dep, widget_dep, mp],
                vala_args: gdk_wayland.found() ? ['--define=HAVE_GDK_WAYLAND'] : [],
                install: true,
                include_directories: config_inc,
                install_dir: mate_applet_libdir
              )


xfce_applet_libdir = join_paths(xp.get_variable(pkgconfig:'libdir'),'xfce4','panel','plugins')
xp_sources = files('xfce4-plugin-appmenu.vala')
xpp = shared_module('appmenu-xfce', xp_sources, vala_config,
                dependencies: [appmenu_dep, widget_dep, xc,xp],
                install: true,
                include_directories: config_inc,
                install_dir: xfce_applet_libdir
              )

budgie_applet_libdir = join_paths(bp.get_variable(pkgconfig:'libdir'),'budgie-desktop','plugins','budgie-appmenu-plugin')
bp_sources = files('budgie-plugin-appmenu.vala')
bpp = shared_module('appmenu-budgie', bp_sources, config, vala_config,
                dependencies: [appmenu_dep, widget_dep, bp],
                install: true,
                include_directories: config_inc,
                install_dir: budgie_applet_libdir
              )

summary(
        {
          'Vala Panel': vp.found(),
          'XFCE': xp.found(),
          'MATE': mp.found(),
          'Budgie': bp.found()
        },
        section: 'GTK-3.0 applets'
        )
