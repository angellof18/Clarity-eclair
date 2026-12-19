#include <stdlib.h>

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
