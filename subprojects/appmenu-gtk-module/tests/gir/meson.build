# Checks that the GIR we generate for the GTK3 parser is consumable from PyGObject.
fs = import('fs')
pymod = import('python')
python = pymod.find_installation('python3', modules: ['gi'], required: false)

if python.found()
    gir_conf = configuration_data()
    gir_conf.set('VERSION', meson.project_version())
    # The test also loads the translator's typelib to print the parsed model.
    gir_conf.set('TRANSLATOR_VERSION', importer_dep.get_variable(pkgconfig: 'version', default_value: importer_dep.version()))

    gir_test = configure_file(
        input: 'test_gir.py',
        output: 'test_gir.py',
        configuration: gir_conf,
    )

    # The parser typelib is generated into this subproject's lib/ build directory.
    typelib_dir = fs.parent(parser_gir[1].full_path())
    gir_path = [typelib_dir]

    # When appmenu-glib-translator is provided by a subproject (e.g. via
    # --force-fallback-for) its typelib and shared library are only inside that
    # subproject's build directory, so girepository and the dynamic linker cannot
    # find them without being told where to look. A system dependency needs neither.
    translator = subproject('appmenu-glib-translator', required: false)
    if translator.found()
        gir_path += fs.parent(translator.get_variable('translator_gir')[1].full_path())
    endif

    test('gir-python', python,
        args: [gir_test],
        env: {
            'ASAN_OPTIONS': 'verify_asan_link_order=0:detect_leaks=0',
            'GI_TYPELIB_PATH': gir_path,
            'LD_LIBRARY_PATH': gir_path,
        },
        depends: [parser_gir],
        suite: 'gir',
    )
endif
