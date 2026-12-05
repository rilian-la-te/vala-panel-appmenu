project(
  'vala-panel-appmenu',
  'vala',
  'c',
version : '26.12',
meson_version : '>=1.3.0',
license : 'LGPL-3.0-or-later',
default_options : ['c_std=gnu11', 'buildtype=debugoptimized', 'warning_level=1']
)

am_cflags = [
    '-fstack-protector',
    '-DGETTEXT_PACKAGE="@0@"'.format(meson.project_name()),
]
add_project_arguments(am_cflags, language: 'c')

vapi_dir = join_paths(meson.current_source_dir(), 'vapi')
add_project_arguments(['--vapidir', vapi_dir], language: 'vala')

##################
# Module imports #
##################

gnome = import('gnome')
i18n = import('i18n')
pkgconfig = import('pkgconfig')

###############
# Directories #
###############
prefix = get_option('prefix')
datadir = get_option('datadir')
localedir = get_option('localedir')
schema_dir = join_paths(get_option('datadir'), 'glib-2.0', 'schemas')


################
# Dependencies #
################
glib_ver = '>=2.52.0'
giounix = dependency('gio-unix-2.0', version: glib_ver)
importer_dep = dependency('appmenu-glib-translator', version: '>=26.12', fallback : ['appmenu-glib-translator', 'translator_dep'])

backend_opt = get_option('wm_backend')
backend_x11 =  'x11' in backend_opt
backend_wayfire = 'wayfire' in backend_opt
backend_polo = 'polo' in backend_opt

xcb = dependency('xcb', required: false)
xcb_icccm = dependency('xcb-icccm', required: false)
xcb_ewmh = dependency('xcb-ewmh', required: false)
backend_x11 = backend_x11 and xcb.found() and xcb_icccm.found() and xcb_ewmh.found()

json_glib = dependency('json-glib-1.0', required: false)
backend_wayfire = backend_wayfire and json_glib.found()

wayland_client = dependency('wayland-client', required: false)
wayland_scanner = dependency('wayland-scanner', native: true, required: false)
backend_polo = backend_polo and wayland_client.found() and wayland_scanner.found()

if(not (backend_x11) and not(backend_wayfire) and not(backend_polo))
    error('No backend available (xcb, json-glib or wayland-client required)')
endif

vp_ver = '>=24.03'
vp = dependency('vala-panel', version:  vp_ver, required: get_option('valapanel'), disabler : true)

mp_ver = '>=1.20'
mp = dependency('libmatepanelapplet-4.0', version: mp_ver, required: get_option('mate'), disabler : true)

xp = dependency('libxfce4panel-2.0', required: get_option('xfce'), disabler : true)
xc = dependency('libxfconf-0', required: get_option('xfce'), disabler : true)
xp = xc.found() ? xp : disabler()

bp = dependency(['budgie-3.0', 'budgie-2.0', 'budgie-1.0'], required: get_option('budgie'), disabler : true)

gtk_ver = '>=3.22.0'
gtk = dependency('gtk+-3.0', version: gtk_ver, required: xp.found() or vp.found() or mp.found() or bp.found())

appmenu_dep = dependency('vala-panel-appmenu-glib', required: get_option('system-lib'))


#################
# Configuration #
#################
conf_data = configuration_data()
conf_data.set('GETTEXT_PACKAGE', meson.project_name())
conf_data.set('LOCALE_DIR', join_paths(prefix,localedir))

config = configure_file(input : 'config.h.in',
               output : 'config.h',
			   configuration : conf_data)
config_inc = include_directories('.')
vala_config = files('vapi/config.vapi')

desktop_kwargs = {
      'type': 'desktop',
      'args' : ['--keyword=Name','--keyword=Description','--keyword=Comment', '--keyword=Help'],
      'po_dir': join_paths(meson.current_source_dir(),'po'),
      'install': true,
}

#################
#  Subprojects  #
#################
subproject('registrar', required: get_option('registrar'))
subproject('jayatana', required: get_option('jayatana'))
subproject('appmenu-gtk-module', required: get_option('appmenu-gtk-module'))

if not appmenu_dep.found()
    subdir('glib')
    subdir('po')
endif
subdir('gtk-3.0')
subdir('applets')
subdir('data')

install_data('README.md', install_dir : join_paths(get_option('datadir'), 'doc', meson.project_name()))
install_data('LICENSE', install_dir : join_paths(get_option('datadir'), 'licenses', meson.project_name()))
