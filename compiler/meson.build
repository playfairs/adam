subdir('core')
subdir('frontend')
subdir('middle')
subdir('backend')
subdir('diagnostics')
subdir('driver')

adam_compiler = static_library(
  'adam_compiler',
  core_sources + frontend_sources + middle_sources + backend_sources + diagnostics_source,
  include_directories: adam_inc,
)

adam_exe = executable(
  'adam',
  driver_source,
  include_directories: adam_inc,
  link_with: adam_compiler,
  install: true,
)
