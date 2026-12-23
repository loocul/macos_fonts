# SPDX-License-Identifier: MIT
project('ft-macsmooth', 'c',
  version: '0.1.0',
  default_options: [
    'c_std=c11',
    'warning_level=2',
    'optimization=2',
  ],
)

cc = meson.get_compiler('c')

ft_dep = dependency('freetype2')
ft_inc = ft_dep.partial_dependency(compile_args: true, includes: true)
hb_dep = dependency('harfbuzz', required: false)
hb_inc = hb_dep.partial_dependency(compile_args: true, includes: true)
thread_dep = dependency('threads')
dl_dep = cc.find_library('dl', required: false)
m_dep = cc.find_library('m', required: false)

ft_macsmooth = shared_library('ft_macsmooth',
  [
    'src/config.c',
    'src/dilation.c',
    'src/filter.c',
    'src/fir_filter.c',
    'src/ft_hook.c',
    'src/outline_dilate.c',
    'src/theme.c',
  ],
  dependencies: [ft_inc, thread_dep, dl_dep, m_dep],
  c_args: ['-fvisibility=hidden', '-D_GNU_SOURCE'],
  install: true,
)

if hb_dep.found()
  l1_probe = shared_library('l1_probe',
    ['tools/l1_probe/probe_l1.c'],
    dependencies: [ft_inc, hb_inc, thread_dep, dl_dep],
    c_args: ['-fvisibility=hidden', '-D_GNU_SOURCE'],
    install: false,
  )
endif

test_unit_standalone = executable('test_unit_standalone',
  [
    'tests/test_unit_standalone.c',
    'src/config.c',
    'src/dilation.c',
    'src/filter.c',
    'src/outline_dilate.c',
    'src/fir_filter.c',
  ],
  include_directories: include_directories('src'),
  dependencies: [ft_dep, thread_dep, m_dep],
  c_args: ['-D_GNU_SOURCE'],
)

test_reentrancy = executable('test_reentrancy',
  'tests/test_reentrancy.c',
  dependencies: [ft_dep, thread_dep],
)

test_advance = executable('test_advance',
  'tests/test_advance.c',
  dependencies: [ft_dep, thread_dep],
)

test_threads = executable('test_threads',
  'tests/test_threads.c',
  dependencies: [ft_dep, thread_dep],
)

test_opsz = executable('test_opsz',
  'tests/test_opsz.c',
  dependencies: [ft_dep, thread_dep],
)

test_fidelity = executable('test_fidelity',
  'tests/test_fidelity.c',
  dependencies: [ft_dep, m_dep],
)

test_l1_refinements = executable('test_l1_refinements',
  'tests/test_l1_refinements.c',
  dependencies: [ft_dep, m_dep],
)

test_vkernel_theme = executable('test_vkernel_theme',
  'tests/test_vkernel_theme.c',
  dependencies: [ft_dep, m_dep],
)

font_root_option = get_option('font_root')
if font_root_option == ''
  font_root = ''
elif font_root_option.startswith('/')
  font_root = font_root_option
else
  font_root = join_paths(meson.project_source_root(), font_root_option)
endif

test('unit_standalone', test_unit_standalone,
  env: {
    'MACSMOOTH_LIB': ft_macsmooth.full_path(),
  },
)

test('reentrancy', test_reentrancy,
  env: {
    'LD_PRELOAD': ft_macsmooth.full_path(),
    'MACSMOOTH_ENABLE': '1',
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)

test('advance_and_exclusions', test_advance,
  env: {
    'MACSMOOTH_LIB': ft_macsmooth.full_path(),
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)

test('threads', test_threads,
  env: {
    'LD_PRELOAD': ft_macsmooth.full_path(),
    'MACSMOOTH_ENABLE': '1',
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)

test('opsz', test_opsz,
  env: {
    'LD_PRELOAD': ft_macsmooth.full_path(),
    'MACSMOOTH_ENABLE': '1',
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)

test('fidelity', test_fidelity,
  env: {
    'MACSMOOTH_LIB': ft_macsmooth.full_path(),
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)

test('l1_refinements', test_l1_refinements,
  env: {
    'MACSMOOTH_LIB': ft_macsmooth.full_path(),
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)

test('vkernel_and_theme', test_vkernel_theme,
  env: {
    'MACSMOOTH_LIB': ft_macsmooth.full_path(),
    'MACSMOOTH_FONT_ROOT': font_root,
  },
)
