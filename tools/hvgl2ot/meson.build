# SPDX-License-Identifier: MIT
project('hvgl2ot', 'c',
  version: '0.1.0',
  default_options: [
    'c_std=c11',
    'warning_level=2',
    'optimization=2',
  ],
)

cc = meson.get_compiler('c')
m_dep = cc.find_library('m', required: false)
ft_dep = dependency('freetype2', required: false)
hb_dep = dependency('harfbuzz', required: false)

extra_c_args = cc.get_supported_arguments([
  '-Wshadow',
  '-Wconversion',
  '-Wno-sign-conversion',
])

inc = include_directories('src')

hvgl2ot_core = static_library('hvgl2ot_core',
  'src/sfnt.c',
  'src/hvgl.c',
  'src/ot_var.c',
  'src/backend_glyf.c',
  'src/backend_varc.c',
  include_directories: inc,
  c_args: extra_c_args,
  dependencies: [m_dep],
)

exe_deps = [m_dep]
exe_c_args = extra_c_args
if ft_dep.found()
  exe_deps += [ft_dep]
  exe_c_args += ['-DHVGL2OT_HAVE_FREETYPE']
endif
if hb_dep.found()
  exe_deps += [hb_dep]
  exe_c_args += ['-DHVGL2OT_HAVE_HARFBUZZ']
endif

hvgl2ot_exe = executable('hvgl2ot',
  'src/main.c',
  include_directories: inc,
  link_with: hvgl2ot_core,
  c_args: exe_c_args,
  dependencies: exe_deps,
  install: false,
)

test_synthetic = executable('test_synthetic',
  'tests/test_synthetic.c',
  include_directories: inc,
  link_with: hvgl2ot_core,
  c_args: extra_c_args,
  dependencies: [m_dep],
)

test('synthetic', test_synthetic, timeout: 60)

font_root_option = get_option('font_root')
if font_root_option == ''
  test_font_root = ''
elif font_root_option.startswith('/')
  test_font_root = font_root_option
else
  test_font_root = join_paths(meson.project_source_root(), font_root_option)
endif

test_hvgl_parse = executable('test_hvgl_parse',
  'tests/test_hvgl_parse.c',
  include_directories: inc,
  link_with: hvgl2ot_core,
  c_args: extra_c_args,
  dependencies: [m_dep],
)
test('hvgl_parse', test_hvgl_parse, timeout: 60,
  env: {'MACSMOOTH_FONT_ROOT': test_font_root})

if ft_dep.found()
  test_backend_glyf = executable('test_backend_glyf',
    'tests/test_backend_glyf.c',
    include_directories: inc,
    link_with: hvgl2ot_core,
    c_args: extra_c_args,
    dependencies: [m_dep, ft_dep],
  )
  test('backend_glyf', test_backend_glyf, timeout: 120,
    env: {'MACSMOOTH_FONT_ROOT': test_font_root})
endif

if ft_dep.found() and hb_dep.found()
  test_backend_varc = executable('test_backend_varc',
    'tests/test_backend_varc.c',
    include_directories: inc,
    link_with: hvgl2ot_core,
    c_args: extra_c_args,
    dependencies: [m_dep, ft_dep, hb_dep],
  )
  test('backend_varc', test_backend_varc, timeout: 120,
    env: {'MACSMOOTH_FONT_ROOT': test_font_root})
endif
