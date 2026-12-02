pymod = import('python')
python = pymod.find_installation('python3', modules: ['gi'], required: false)

if python.found()
    fs = import('fs')
    typelib_dir = fs.parent(translator_gir[1].full_path())
    gir_conf = configuration_data()
    gir_conf.set('VERSION', meson.project_version())

    gir_test = configure_file(
        input: 'test_gir.py',
        output: 'test_gir.py',
        configuration: gir_conf,
    )

    # A typelib installed system-wide would satisfy require_version() and make
    # this pass against a stale library, so fail if one is already present.
    test('gir-python', python,
        args: [gir_test],
        env: {
            'ASAN_OPTIONS': 'verify_asan_link_order=0:detect_leaks=0',
            'GI_TYPELIB_PATH': typelib_dir,
            'LD_LIBRARY_PATH': typelib_dir,
        },
        depends: [translator_gir, translator_lib],
        suite: 'gir',
    )
endif
