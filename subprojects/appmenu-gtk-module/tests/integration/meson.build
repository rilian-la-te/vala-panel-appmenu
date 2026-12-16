lib_files =  files('comparator.c', 'test-helper.c')

lib_files = files('comparator.c', 'test-helper.c')
test_inc  = include_directories('.')

gtk_variants = {}
foreach ver, gtk_deps : {
    'gtk3': [gtk3, gtk3_parser_dep],
    'gtk4': [gtk4, gtk4_parser_dep],
  }
    deps = gtk_deps + [importer_dep]
    lib  = static_library(f'test_@ver@_module', lib_files,
        dependencies:        deps,
        include_directories: test_inc,
    )
    gtk_variants += {ver: {'dependencies': deps, 'link_whole': lib}}
endforeach
lsan_supp = meson.current_source_dir() / 'gtk-lsan.supp'

fs = import('fs')

add_test_setup('lsan',
  env: ['LSAN_OPTIONS=suppressions=' + lsan_supp + ':print_suppressions=1'],
  is_default: true,
)


roundtrip_sources = files(
  'menu-roundtrip-static.c',
  'menu-roundtrip-radio.c'
)

names = [
    'action-types',
    'checkbox-source',
    'checkbox-target',
    'init-finished',
    'radio-source',
    'radio-target',
    'radio-widget-frozen',
    'dynamic-bypass',
    'importer-churn',
    'regular-activate'
]

foreach ver, variant_kwargs : gtk_variants
    foreach src : roundtrip_sources
        name = fs.stem(src.full_path())

        rt = executable(name + '-' + ver, src,
            kwargs: variant_kwargs,
        )
        test(name + '-' + ver, rt)
    endforeach
endforeach

foreach ver, variant_kwargs : gtk_variants
    foreach name : names
        exe = executable(name + '-' + ver, name + '.c', 'test-main.c',
            kwargs: variant_kwargs,
        )
        test(name + '-' + ver, exe)
    endforeach
endforeach