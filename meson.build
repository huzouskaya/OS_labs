project('lab2', 'c',
  default_options : ['c_std=c11', 'warning_level=2'])

cc = meson.get_compiler('c')

if host_machine.system() == 'windows'
  platform_sources = files('platform_win.c')
  platform_deps = []
else
  platform_sources = files('platform_posix.c')
  platform_deps = [cc.find_library('m', required : false)]
endif

executable('simulator',
  files('simulator.c') + platform_sources,
  dependencies : platform_deps,
  install : true)

executable('lab2',
  files('main.c') + platform_sources,
  dependencies : platform_deps,
  install : true)