sources = files(
    'helper-desktop.vala',
    'helper-dbus.vala',
    'helper-dbusmenu.vala',
    'helper-menumodel.vala',
    'backend.c',
    'backend.h',
    'provider.c',
    'provider.h',
    'helper.c',
    'helper.h',
    'registrar.c',
    'registrar.h',
    'launcher.c',
    'launcher.h',
    'register.c',
    'matcher.c',
    'matcher.h',
    'ccode.vapi',
)

menuprovider_dbus = gnome.gdbus_codegen(
    'registrar-interface',
    sources: 'com.canonical.AppMenu.Registrar.xml',
    interface_prefix: 'com.canonical.Appmenu',
    autocleanup: 'all',
    namespace: 'Registrar'
)

xcb_src = files(
    'appmenu-x11.vala',
    'xcb-aux.vapi',
)

xcb_c_src = files(
    'xcb-aux.c',
    'xcb-aux.h',
)

wayfire_src = files(
    'appmenu-wayfire.vala'
) 

mate_src = files(
    'appmenu-mate.vala',
    'mate-wayland.vapi',
)

mate_c_src = files(
    'mate-wayland.c',
    'mate-wayland.h',
)

libres = gnome.compile_resources(
    'lib', 'ui/libappmenu.gresource.xml',
    source_dir: 'ui',
    c_name: 'lib'
)
valac = meson.get_compiler('vala')
posix_dep = valac.find_library('posix')
appmenu_deps = [giounix, importer_dep, posix_dep]
appmenu_pc = [giounix, importer_dep]
if backend_x11
    xcb_lib = static_library('xcb', xcb_c_src, dependencies: [xcb, xcb_icccm, xcb_ewmh, giounix])
    xcb_inline = declare_dependency(include_directories: include_directories('.'), link_whole: xcb_lib)
    sources += xcb_src
	appmenu_deps += xcb_inline
    appmenu_pc += [xcb, xcb_icccm, xcb_ewmh]
endif

if backend_wayfire
    sources += wayfire_src
    appmenu_deps += json_glib
    appmenu_pc += json_glib
endif

if backend_mate
    wl_mod = import('unstable-wayland')
    mate_protocol = wl_mod.scan_xml(files('protocols/mate-appmenu-v1.xml'), client: true, server: false)
    mate_lib = static_library('mate-wayland', mate_c_src, mate_protocol, dependencies: [wayland_client, giounix])
    mate_inline = declare_dependency(include_directories: include_directories('.'), link_whole: mate_lib)
    sources += mate_src
    appmenu_deps += mate_inline
    appmenu_pc += wayland_client
endif

appmenu_name = meson.project_name()+'-glib'

appmenu_lib = library(appmenu_name,
        sources, menuprovider_dbus, config, vala_config, libres,
        dependencies: appmenu_deps,
        include_directories: config_inc,
        version: meson.project_version(),
        link_args: ['-Wl,--version-script=' + meson.current_source_dir() / 'vala-panel-appmenu.map'],
        vala_vapi: appmenu_name + '-internal.vapi',
        install: true,
        soversion: 0,
        pic: true
    )
appmenu_inc = [include_directories('.'), include_directories('..')]

appmenu_public = ['provider.h']
pkgconfig.generate(appmenu_lib,
             name: appmenu_name,
             description: 'A library for HUDs and GlobalMenu widgets for getting a MenuModel and ActionGroup of current window',
             requires: [giounix, importer_dep],
             requires_private: appmenu_pc,
             extra_cflags: ['-I${includedir}/'+appmenu_name]
            )
install_headers(appmenu_public, subdir : appmenu_name)
nsname = 'GlobalMenu'
appmenu_gir = gnome.generate_gir(appmenu_lib,
                    sources: appmenu_public,
                    includes: ['GObject-2.0', 'Gio-2.0'],
                    header: appmenu_public,
                    namespace: nsname,
                    identifier_prefix: 'GlobalMenu',
                    symbol_prefix: 'global_menu',
                    nsversion: meson.project_version(),
                    install: true
)

metadata = configure_file(
            input : 'metadata.in',
            output : nsname+'-'+meson.project_version()+'.metadata',
            copy: true
            )

appmenu_vapi = gnome.generate_vapi(appmenu_name,
    sources: appmenu_gir[0],
    packages: 'gio-2.0',
    metadata_dirs: meson.current_build_dir(),
    install: true,
)

appmenu_dep = declare_dependency(
    include_directories: appmenu_inc,
    dependencies: [giounix, importer_dep, appmenu_vapi],
    link_with: appmenu_lib
)

summary(
        {
          'X11': backend_x11,
          'Wayfire': backend_wayfire,
          'MATE': backend_mate
        },
        section: appmenu_name + ' backends'
        )
