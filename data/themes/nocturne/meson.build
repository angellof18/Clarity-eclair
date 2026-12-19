subdir('images')
nocturne_vectors = theme_vectors

themes += custom_target('themes_nocturne', input: 'nocturne.edc', output: 'nocturne.edj',
  depfile: '@BASENAME@.d',
  depend_files: theme_vectors,
  command: [edje_cc, '-deps', '@DEPFILE@', '-id', meson.current_source_dir() / 'images',
    '-fd', meson.project_source_root() / 'data/fonts', '@INPUT@', '@OUTPUT@'],
  install: true, install_dir: data_dir / 'themes')
