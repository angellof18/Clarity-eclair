#!/usr/bin/env python3
"""Eclair: register the "Clarity" theme (native window + system colour classes).

Run from the project root, after unpacking eclair-clarity-theme.tar.gz so that
data/themes/clarity/ exists. Idempotent: a second run says "ya parchado".
Nothing is written unless every anchor is found exactly once.
"""
import re, sys
from pathlib import Path

root = Path('.')
files = {
    'meson':   root / 'data/meson.build',
    'dialogs': root / 'src/lib/eclair_dialogs.c',
    'ui_h':    root / 'src/lib/eclair_ui.h',
    'ui_c':    root / 'src/lib/eclair_ui.c',
    'window':  root / 'src/lib/eclair_window.c',
}
for k, p in files.items():
    if not p.exists():
        sys.exit(f'No encuentro {p}: ejecuta el script desde la raiz del proyecto Eclair.')
if not (root / 'data/themes/clarity/clarity.edc').exists():
    sys.exit('Falta data/themes/clarity/clarity.edc: descomprime primero el tema.')

txt = {k: p.read_text() for k, p in files.items()}
if "subdir('themes/clarity')" in txt['meson'] and 'eclair_ui_colors_watch' in txt['ui_c']:
    sys.exit('ya parchado')

def once(key, old, new):
    n = txt[key].count(old)
    if n != 1:
        sys.exit(f'ABORTADO: en {files[key]} el ancla aparece {n} veces (se esperaba 1):\n{old}')
    txt[key] = txt[key].replace(old, new)

# ---- data/meson.build
once('meson', "subdir('themes/midnight')\n", "subdir('themes/midnight')\nsubdir('themes/clarity')\n")

# ---- theme list in the dialogs
once('dialogs', '   { "Crazy Lab", PACKAGE_DATA_DIR "/themes/crazy_lab.edj" }\n',
     '   { "Crazy Lab", PACKAGE_DATA_DIR "/themes/crazy_lab.edj" },\n'
     '   { "Clarity", PACKAGE_DATA_DIR "/themes/clarity.edj" }\n')
m = re.search(r'\[(\d+)\]\s*=\s*\{\s*\n\s*\{ "Default"', txt['dialogs'])
if m:   # the table has an explicit size: grow it
    txt['dialogs'] = (txt['dialogs'][:m.start(1)] + str(int(m.group(1)) + 1) + txt['dialogs'][m.end(1):])
    print('Tabla de temas con tamaño explicito: %s -> %d' % (m.group(1), int(m.group(1)) + 1))

# ---- eclair_ui.h
once('ui_h', 'void eclair_ui_theme_source_set(Evas_Object *widget, const char *path);\n',
     'void eclair_ui_theme_source_set(Evas_Object *widget, const char *path);\n'
     '/* Keeps the Edje colour classes of a theme (":bg", ":fg", ...) in sync with the\n'
     ' * system Elementary theme, including when the desktop palette changes. */\n'
     'void eclair_ui_colors_watch(Evas_Object *window);\n')

# ---- eclair_ui.c
txt['ui_c'] = txt['ui_c'].rstrip('\n') + '''

/* Colour classes used by the Clarity player theme. They are copied from the
 * system Elementary theme so the player follows its light/dark palette. */
static const char *const _colour_classes[] = {
   ":bg", ":fg", ":selected", "/bg/normal/frame", "/bg/normal/entry", "/bg/normal/button",
   "/bg/pressed/button", "/fg/disabled/button", "/bg/selected/list/item"
};
static Evas_Object *_colour_window;
static Ecore_Event_Handler *_colour_handler;

static void _colours_sync(void)
{
   if (!_colour_window) return;
   /* Probe a separate theme: the player theme is an overlay on the default one. */
   Elm_Theme *probe = elm_theme_new();
   elm_theme_set(probe, elm_theme_get(NULL));
   Evas_Object *layout = elm_layout_add(_colour_window);
   elm_object_theme_set(layout, probe);
   for (unsigned i = 0; i < EINA_C_ARRAY_LENGTH(_colour_classes); ++i)
      edje_color_class_del(_colour_classes[i]);
   if (elm_layout_theme_set(layout, "button", "base", "default"))
   {
      Evas_Object *edje = elm_layout_edje_get(layout);
      for (unsigned i = 0; i < EINA_C_ARRAY_LENGTH(_colour_classes); ++i)
      {
         int c[12];
         if (edje_object_color_class_get(edje, _colour_classes[i], &c[0], &c[1], &c[2], &c[3],
                                         &c[4], &c[5], &c[6], &c[7], &c[8], &c[9], &c[10], &c[11]))
            edje_color_class_set(_colour_classes[i], c[0], c[1], c[2], c[3], c[4], c[5],
                                 c[6], c[7], c[8], c[9], c[10], c[11]);
      }
   }
   evas_object_del(layout);
   elm_theme_free(probe);
}

static Eina_Bool _colours_changed(void *data, int type, void *event)
{
   _colours_sync();
   return ECORE_CALLBACK_PASS_ON;
}

static void _colours_window_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   if (obj != _colour_window) return;
   _colour_window = NULL;
   if (_colour_handler) ecore_event_handler_del(_colour_handler);
   _colour_handler = NULL;
}

void eclair_ui_colors_watch(Evas_Object *window)
{
   if (!window) return;
   _colour_window = window;
   evas_object_event_callback_add(window, EVAS_CALLBACK_DEL, _colours_window_deleted, NULL);
   if (!_colour_handler)
      _colour_handler = ecore_event_handler_add(ELM_EVENT_CONFIG_ALL_CHANGED, _colours_changed, NULL);
   _colours_sync();
}
'''

# ---- eclair_window.c: themes that ask for it (data item) follow the palette
once('window', '   if (title) elm_win_title_set(new_window->window, title);\n',
     '   if (title) elm_win_title_set(new_window->window, title);\n'
     '   {\n'
     '      /* Themes with the data item "eclair.theme.colors" use system colour classes. */\n'
     '      char *colours = edje_file_data_get(edje_file, "eclair.theme.colors");\n'
     '      if (colours && !strcmp(colours, "1")) eclair_ui_colors_watch(new_window->window);\n'
     '      free(colours);\n'
     '   }\n')

for k, p in files.items():
    p.write_text(txt[k])
print('Parcheado:', ', '.join(str(p) for p in files.values()))
