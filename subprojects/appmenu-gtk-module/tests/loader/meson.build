pymod = import('python')
python = pymod.find_installation('python3', modules: ['gi'], required: false)

subdir('immodules')
subdir('mods4')
subdir('gtk3-only-mods4')
subdir('etc/appmenu-gtk-module')
subdir('etc-gtk3-only/appmenu-gtk-module')

base_env = environment({
    'GSETTINGS_BACKEND': 'memory',
    'NO_AT_BRIDGE': '1',
    'GTK_PATH': meson.current_build_dir(),
    'XDG_CONFIG_DIRS': meson.current_build_dir() / 'etc',
    'HOME': meson.current_build_dir(),
})

# Disable ASAN for loader now - I do not watch over GTK bugs
base_env.append('ASAN_OPTIONS', 'detect_leaks=0', separator: ':')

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
    py_env = base_env
    if get_option('b_sanitize').contains('address')
        cc = meson.get_compiler('c')
        libasan = run_command(cc.cmd_array(), '-print-file-name=libasan.so', check: true).stdout().strip()
        py_env.prepend('LD_PRELOAD', libasan, separator: ':')
    endif

    test('loader-gtk4-python', python,
        depends: [ldr, tm4],
        args: [meson.current_source_dir() / 'gtk4-app.py'],
        env: py_env,
        suite: ['loader'],
    )
endif

gtk4_app_absent = executable('loader-gtk4-app-must-not-load', 'gtk4-app.c',
    dependencies: [gtk4],
    c_args: ['-DINVERTED=1'],
    build_by_default: true,
)

absent_env = base_env
absent_env.set('XDG_CONFIG_DIRS', meson.current_build_dir() / 'etc-gtk3-only')

test('loader-gtk4-refuses-gtk3-name', gtk4_app_absent,
    env: absent_env,
    depends: [ldr, tm3],
    suite: ['loader'],
)
