pymod = import('python')
python = pymod.find_installation('python3', modules: ['gi'], required: false)

subdir('immodules')
subdir('mods4')
subdir('gtk3-only-mods4')
subdir('etc/appmenu-gtk-module')
subdir('etc-gtk3-only/appmenu-gtk-module')

base_env = {
    'GSETTINGS_BACKEND': 'memory',
    'NO_AT_BRIDGE': '1',
    'GTK_PATH': meson.current_build_dir(),
    'XDG_CONFIG_DIRS': meson.current_build_dir() / 'etc',
    'HOME': meson.current_build_dir(),
}

gtk4_app = executable('loader-gtk4-app', 'gtk4-app.c',
    dependencies: [gtk4],
    build_by_default: true,
)

test('loader-gtk4-c', gtk4_app,
    env: base_env,
    depends: [ldr, tm4],
    suite: ['loader'],
)

if python.found()
    test('loader-gtk4-python', python,
        depends: [ldr, tm4],
        args: [meson.current_source_dir() / 'gtk4-app.py'],
        env: base_env,
        suite: ['loader'],
    )
endif

gtk4_app_absent = executable('loader-gtk4-app-must-not-load', 'gtk4-app.c',
    dependencies: [gtk4],
    c_args: ['-DINVERTED=1'],
    build_by_default: true,
)

test('loader-gtk4-refuses-gtk3-name', gtk4_app_absent,
    env: base_env + {'XDG_CONFIG_DIRS': meson.current_build_dir() / 'etc-gtk3-only'},
    depends: [ldr, tm3],
    suite: ['loader'],
)
