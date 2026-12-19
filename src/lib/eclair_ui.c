#include <stdlib.h>
#include <stdio.h>

#include <Edje.h>

#include "eclair_compat.h"
#include "eclair_ui.h"

static void _theme_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   eina_stringshare_del(data);
}

void eclair_ui_theme_source_set(Evas_Object *widget, const char *path)
{
   if (!widget || !path ||
       !edje_file_group_exists(path, "eclair/editor")) return;
   const char *file = eina_stringshare_add(path);
   evas_object_data_set(widget, "eclair-theme-file", file);
   evas_object_event_callback_add(widget, EVAS_CALLBACK_DEL, _theme_deleted, (void *)file);
}

void eclair_ui_theme_apply(Evas_Object *widget, const char *path)
{
   if (!widget || !path ||
       !edje_file_group_exists(path, "eclair/editor")) return;
   Elm_Theme *theme = elm_theme_new();
   if (!theme) return;
   elm_theme_ref_set(theme, elm_theme_default_get());
   char *absolute = eclair_realpath(path);
   elm_theme_overlay_add(theme, absolute ? absolute : path);
   free(absolute);
   elm_object_theme_set(widget, theme);
   eclair_ui_theme_source_set(widget, path);
   /* Widgets retain their own reference, including their child widgets. */
   elm_theme_free(theme);
}

/* Colour classes used by the Clarity player theme (COLOURS-V3). They are copied from
 * the system Elementary theme so the player follows its light/dark palette. Several
 * windows (main, playlist, equalizer, cover) are created and some are destroyed
 * again: the watch must survive until the last of them is gone. */
static const char *const _colour_classes[] = {
   ":bg", ":fg", ":selected", "/bg/normal/frame", "/bg/normal/entry", "/bg/normal/button",
   "/bg/pressed/button", "/fg/disabled/button", "/bg/selected/list/item"
};
#define COLOUR_CLASSES EINA_C_ARRAY_LENGTH(_colour_classes)
#define COLOUR_WINDOWS_MAX 8
static int _colour_cache[COLOUR_CLASSES][12];
static Eina_Bool _colour_have[COLOUR_CLASSES];
static Evas_Object *_colour_windows[COLOUR_WINDOWS_MAX];
static Ecore_Event_Handler *_colour_handler;
static Ecore_Timer *_colour_dog;

static Evas_Object *_colours_any_window(void)
{
   for (unsigned i = 0; i < COLOUR_WINDOWS_MAX; ++i)
      if (_colour_windows[i]) return _colour_windows[i];
   return NULL;
}

static void _colours_apply_cache(void)
{
   for (unsigned i = 0; i < COLOUR_CLASSES; ++i)
   {
      int *c = _colour_cache[i];
      if (_colour_have[i])
         edje_color_class_set(_colour_classes[i], c[0], c[1], c[2], c[3], c[4], c[5],
                              c[6], c[7], c[8], c[9], c[10], c[11]);
   }
}

static void _colours_sync(void)
{
   Evas_Object *window = _colours_any_window();
   if (!window) return;
   /* Probe a separate theme: the player theme is an overlay on the default one. */
   Elm_Theme *probe = elm_theme_new();
   elm_theme_set(probe, elm_theme_get(NULL));
   Evas_Object *layout = elm_layout_add(window);
   elm_object_theme_set(layout, probe);
   /* Drop the previous values so the probe reads the theme, not our own copy. */
   for (unsigned i = 0; i < COLOUR_CLASSES; ++i)
      edje_color_class_del(_colour_classes[i]);
   Evas_Object *edje = elm_layout_theme_set(layout, "button", "base", "default")
                       ? elm_layout_edje_get(layout) : NULL;
   for (unsigned i = 0; i < COLOUR_CLASSES; ++i)
   {
      int *c = _colour_cache[i];
      if (edje && edje_object_color_class_get(edje, _colour_classes[i], &c[0], &c[1], &c[2],
                                              &c[3], &c[4], &c[5], &c[6], &c[7], &c[8], &c[9],
                                              &c[10], &c[11]))
         _colour_have[i] = EINA_TRUE;
   }
   /* A failed or partial read keeps the last good value: never leave a class
    * undefined, or every tinted part turns white. */
   _colours_apply_cache();
   evas_object_del(layout);
   elm_theme_free(probe);
}

static Eina_Bool _colours_changed(void *data, int type, void *event)
{
   fprintf(stderr, "[clarity] t=%.1f configuracion cambiada: resincronizo colores\n", ecore_time_get());
   _colours_sync();
   return ECORE_CALLBACK_PASS_ON;
}

/* Safety net: if something removes a colour class, say when and put them back. */
static Eina_Bool _colours_watchdog(void *data)
{
   if (!_colours_any_window()) return ECORE_CALLBACK_RENEW;
   for (unsigned i = 0; i < COLOUR_CLASSES; ++i)
   {
      int c[12];
      if (_colour_have[i] &&
          !edje_color_class_get(_colour_classes[i], &c[0], &c[1], &c[2], &c[3], &c[4], &c[5],
                                &c[6], &c[7], &c[8], &c[9], &c[10], &c[11]))
      {
         fprintf(stderr, "[clarity] t=%.1f PERDIDA la clase %s -> restauro\n",
                 ecore_time_get(), _colour_classes[i]);
         _colours_apply_cache();
         break;
      }
   }
   return ECORE_CALLBACK_RENEW;
}

static void _colours_window_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   for (unsigned i = 0; i < COLOUR_WINDOWS_MAX; ++i)
      if (_colour_windows[i] == obj) _colour_windows[i] = NULL;
}

void eclair_ui_colors_watch(Evas_Object *window)
{
   if (!window) return;
   Eina_Bool known = EINA_FALSE;
   for (unsigned i = 0; i < COLOUR_WINDOWS_MAX; ++i)
      if (_colour_windows[i] == window) known = EINA_TRUE;
   if (!known)
   {
      for (unsigned i = 0; i < COLOUR_WINDOWS_MAX; ++i)
         if (!_colour_windows[i])
         {
            _colour_windows[i] = window;
            evas_object_event_callback_add(window, EVAS_CALLBACK_DEL, _colours_window_deleted, NULL);
            break;
         }
   }
   if (!_colour_handler)
      _colour_handler = ecore_event_handler_add(ELM_EVENT_CONFIG_ALL_CHANGED, _colours_changed, NULL);
   if (!_colour_dog) _colour_dog = ecore_timer_add(1.0, _colours_watchdog, NULL);
   _colours_sync();
}
