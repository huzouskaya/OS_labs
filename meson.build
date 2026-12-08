project('lab5', 'c',
  default_options : ['c_std=c11', 'warning_level=2'])

cc = meson.get_compiler('c')

if host_machine.system() == 'windows'
  platform_sources = files('platform_win.c')
  platform_deps = [cc.find_library('ws2_32', required : true)]
else
  platform_sources = files('platform_posix.c')
  platform_deps = [cc.find_library('pthread', required : true)]
endif

executable('server',
  files('server.c') + platform_sources,
  dependencies : platform_deps,
  install : true)

executable('client',
  files('client.c') + platform_sources,
  dependencies : platform_deps,
  install : true)