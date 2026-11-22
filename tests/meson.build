compiler_test = executable(
  'test_compiler',
  'test_compiler.c',
  include_directories: adam_inc,
  link_with: adam_compiler,
)
test('compiler', compiler_test)

if host_machine.system() == 'darwin' and host_machine.cpu_family() == 'aarch64'
  integration_test = executable(
    'test_integration',
    'integration/test_integration.c',
    include_directories: adam_inc,
  )
  test('integration', integration_test,
    args: [adam_exe.full_path(), meson.current_source_dir() / 'integration/test_main.atm', '10'])
  test('integer-overflow', integration_test,
    args: [adam_exe.full_path(), meson.current_source_dir() / 'integration/test_overflow.atm', '1'])
  test('signed-division', integration_test,
    args: [adam_exe.full_path(), meson.current_source_dir() / 'integration/test_division.atm', '254'])
  test('division-overflow', integration_test,
    args: [adam_exe.full_path(), meson.current_source_dir() / 'integration/test_division_overflow.atm', '255'])
  test('runtime-division-by-zero', integration_test,
    args: [adam_exe.full_path(), meson.current_source_dir() / 'integration/test_division_zero.atm', 'trap'])
endif
