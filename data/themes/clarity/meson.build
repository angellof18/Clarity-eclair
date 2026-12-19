themes += custom_target('themes_clarity', input: 'clarity.edc', output: 'clarity.edj',
  depfile: '@BASENAME@.d',
  command: [edje_cc, '-deps', '@DEPFILE@', '-id', meson.current_source_dir() / 'images',
    '-fd', meson.project_source_root() / 'data/fonts', '@INPUT@', '@OUTPUT@'],
  install: true, install_dir: data_dir / 'themes')
