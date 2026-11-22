project('adam', 'c', version: '0.1.0', meson_version: '>=1.2.0',
  default_options: ['c_std=c17', 'warning_level=2'])

adam_inc = include_directories('include')
subdir('compiler')

if get_option('build_tests')
  subdir('tests')
endif

