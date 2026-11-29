sources = files(
    'menu-widget.vala',
)

wres = gnome.compile_resources(
    'widget', 'libmenuwidget.gresource.xml',
    source_dir: '.',
    build_by_default: false,
    c_name: 'widget'
)
valac = meson.get_compiler('vala')
posix_dep = valac.find_library('posix')

widget_lib = static_library('libmenuwidget-gtk3',
    sources, vala_config, config,
    dependencies: [gtk, appmenu_dep],
    include_directories: config_inc,
    build_by_default : false,
    pic: true
)
widget_inc = include_directories('.')
widget_dep = declare_dependency(
    include_directories: widget_inc,
    dependencies: [gtk, giounix],
    sources: wres,
    link_whole: widget_lib
)
