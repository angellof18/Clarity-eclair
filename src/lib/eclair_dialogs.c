#include <Elementary.h>
#include <Ecore_File.h>
#include <stdint.h>
#include <stdio.h>
#include "eclair_scale.h"
#include "eclair_ui.h"
#include "eclair_media_file.h"
#include "eclair_window.h"
#include "eclair_dialogs.h"
#include "config.h"
#include "eclair.h"
#include "eclair_config.h"
#include "eclair_playlist.h"
#include "eclair_playlist_container.h"
#include "eclair_utils.h"
#include "eclair_menu.h"

static void _eclair_dialogs_menu_on_about(Eclair_Menu_Item *item, void *data);

static void _eclair_dialogs_file_open(Eclair_Dialogs_Manager *manager, int action);
static void _eclair_dialogs_menu_on_invert_selection(Eclair_Menu_Item *item, void *data);
static void _eclair_dialogs_menu_on_remove_unselected(Eclair_Menu_Item *item, void *data);
static void _eclair_dialogs_menu_on_remove_all(Eclair_Menu_Item *item, void *data);
static void _eclair_dialogs_menu_on_playlist_window(Eclair_Menu_Item *item, void *data);
static void _eclair_dialogs_menu_on_add_song(Eclair_Menu_Item *item, void *data); /* PLAYLISTS-FILTER */

/* Defer skin destruction until the menu/file selector callback returns. */
static void _eclair_dialogs_theme_apply(void *data)
{
   Eclair_Dialogs_Manager *manager = data;
   char *path = manager->pending_theme;
   Eclair *app = manager->eclair;
   manager->theme_job = NULL;
   manager->pending_theme = NULL;
   if (!eclair_theme_set(app, path)) {
      _eclair_dialogs_file_open(manager, 3);
      if (manager->file_error)
         elm_object_text_set(manager->file_error, "Unable to load this player theme. The current theme is still active.");
   }
   free(path);
}

static void _eclair_dialogs_theme_queue(Eclair_Dialogs_Manager *manager, const char *path)
{
   if (manager->theme_job) ecore_job_del(manager->theme_job);
   free(manager->pending_theme);
   manager->pending_theme = strdup(path);
   manager->theme_job = ecore_job_add(_eclair_dialogs_theme_apply, manager);
}

static const struct
{
   const char *label, *file;
} _eclair_themes[] = {
   { "Default", PACKAGE_DATA_DIR "/themes/default.edj" },
   { "Gant", PACKAGE_DATA_DIR "/themes/gant.edj" },
   { "Nocturne", PACKAGE_DATA_DIR "/themes/nocturne.edj" },
   { "Folio", PACKAGE_DATA_DIR "/themes/folio.edj" },
   { "Frequency", PACKAGE_DATA_DIR "/themes/frequency.edj" },
   { "Voltage", PACKAGE_DATA_DIR "/themes/voltage.edj" },
   { "Undertow", PACKAGE_DATA_DIR "/themes/undertow.edj" },
   { "Midnight", PACKAGE_DATA_DIR "/themes/midnight.edj" },
   { "Atelier", PACKAGE_DATA_DIR "/themes/atelier.edj" },
   { "Observatory", PACKAGE_DATA_DIR "/themes/observatory.edj" },
   { "Crazy Lab", PACKAGE_DATA_DIR "/themes/crazy_lab.edj" },
   { "Clarity", PACKAGE_DATA_DIR "/themes/clarity.edj" }
};

static void _eclair_dialogs_theme_deleted(void *data, Evas *canvas EINA_UNUSED,
                                           Evas_Object *object EINA_UNUSED, void *event EINA_UNUSED)
{
   Eclair_Dialogs_Manager *manager = data;
   manager->theme_popup = NULL;
}

static void _eclair_dialogs_theme_close(void *data, Evas_Object *object EINA_UNUSED,
                                        void *event EINA_UNUSED)
{
   Eclair_Dialogs_Manager *manager = data;
   evas_object_del(manager->theme_popup);
}

static void _eclair_dialogs_theme_selected(void *data, Evas_Object *radio, void *event EINA_UNUSED)
{
   Eclair_Dialogs_Manager *manager = data;
   int selected = elm_radio_value_get(radio) - 1;
   if (selected < 0 || (unsigned int)selected >= EINA_C_ARRAY_LENGTH(_eclair_themes)) return;
   _eclair_dialogs_theme_close(manager, NULL, NULL);
   _eclair_dialogs_theme_queue(manager, _eclair_themes[selected].file);
}

static void _eclair_dialogs_theme_custom(void *data, Evas_Object *object EINA_UNUSED,
                                         void *event EINA_UNUSED)
{
   Eclair_Dialogs_Manager *manager = data;
   _eclair_dialogs_theme_close(manager, NULL, NULL);
   _eclair_dialogs_file_open(manager, 3);
}

static void _eclair_dialogs_themes_show(Eclair_Menu_Item *item EINA_UNUSED, void *data)
{
   Eclair_Dialogs_Manager *manager = data;
   if (manager->theme_popup) return;

   Evas_Object *popup = elm_popup_add(manager->eclair->gui_window->window);
   if (!popup) return;
   manager->theme_popup = popup;
   evas_object_event_callback_add(popup, EVAS_CALLBACK_DEL, _eclair_dialogs_theme_deleted, manager);
   evas_object_smart_callback_add(popup, "block,clicked", _eclair_dialogs_theme_close, manager);
   elm_object_part_text_set(popup, "title,text", "Theme");
   elm_popup_scrollable_set(popup, EINA_TRUE);

   Evas_Object *table = elm_table_add(popup);
   Evas_Object *group = NULL;
   elm_table_homogeneous_set(table, EINA_TRUE);
   elm_table_padding_set(table, ELM_SCALE_SIZE(10), ELM_SCALE_SIZE(3));
   const char *current = manager->eclair->gui_theme_file;
   int selected = 0;
   for (unsigned int i = 0; i < EINA_C_ARRAY_LENGTH(_eclair_themes); i++)
     {
        Evas_Object *radio = elm_radio_add(table);
        elm_object_text_set(radio, _eclair_themes[i].label);
        elm_radio_state_value_set(radio, i + 1);
        if (group) elm_radio_group_add(radio, group);
        else group = radio;
        if (current && !strcmp(current, _eclair_themes[i].file)) selected = i + 1;
        evas_object_size_hint_align_set(radio, 0, 0.5);
        evas_object_size_hint_weight_set(radio, EVAS_HINT_EXPAND, 0);
        elm_table_pack(table, radio, i % 2, i / 2, 1, 1);
        evas_object_smart_callback_add(radio, "changed", _eclair_dialogs_theme_selected, manager);
        evas_object_show(radio);
     }
   elm_radio_value_set(group, selected);
   elm_object_content_set(popup, table);
   evas_object_show(table);

   Evas_Object *custom = elm_button_add(popup);
   elm_object_text_set(custom, "Choose Custom Theme…");
   evas_object_smart_callback_add(custom, "clicked", _eclair_dialogs_theme_custom, manager);
   elm_object_part_content_set(popup, "button1", custom);
   evas_object_show(popup);
}

//Initialize dialogs manager
void eclair_dialogs_init(Eclair_Dialogs_Manager *dialogs_manager, Eclair *eclair)
{
   if (!dialogs_manager || !eclair)
      return;

   memset(dialogs_manager, 0, sizeof(*dialogs_manager));
   dialogs_manager->eclair = eclair;

   //Create the menu
   dialogs_manager->menu = eclair_menu_new(eclair->gui_window->window);
   dialogs_manager->menu_playlist_item = eclair_menu_add_item_with_icon(dialogs_manager->menu, "Playlist", "view-list-details");

   Eclair_Menu_Item *themes = eclair_menu_add_item_with_icon(dialogs_manager->menu, "Theme", "preferences-desktop-theme");
   eclair_menu_item_callback_set(themes, _eclair_dialogs_themes_show, dialogs_manager);

   dialogs_manager->menu_playlist_menu = eclair_menu_new(eclair->gui_window->window);
   Eclair_Menu *playlist = dialogs_manager->menu_playlist_menu;
   Eclair_Menu_Item *editor = eclair_menu_add_item_with_icon(playlist, "Playlist Editor", "view-list-details");
   eclair_menu_item_callback_set(editor, _eclair_dialogs_menu_on_playlist_window, eclair);
   Eclair_Menu_Item *add_song = eclair_menu_add_item_with_icon(playlist, "Add Song to Playlist", "list-add"); /* PLAYLISTS-FILTER */
   eclair_menu_item_callback_set(add_song, _eclair_dialogs_menu_on_add_song, eclair);
   eclair_menu_add_seperator(playlist);
   Eclair_Menu_Item *action = eclair_menu_add_item_with_icon(playlist, "Invert Selection", "edit-select-all");
   eclair_menu_item_callback_set(action, _eclair_dialogs_menu_on_invert_selection, eclair);
   action = eclair_menu_add_item_with_icon(playlist, "Remove Unselected", "list-remove");
   eclair_menu_item_callback_set(action, _eclair_dialogs_menu_on_remove_unselected, eclair);
   action = eclair_menu_add_item_with_icon(playlist, "Remove All", "edit-delete");
   eclair_menu_item_callback_set(action, _eclair_dialogs_menu_on_remove_all, eclair);
   eclair_menu_attach_to_item(playlist, dialogs_manager->menu_playlist_item);
   dialogs_manager->menu_about_item = eclair_menu_add_item_with_icon(dialogs_manager->menu, "About", "help-about");
   eclair_menu_item_callback_set(dialogs_manager->menu_about_item, _eclair_dialogs_menu_on_about, dialogs_manager);
}

//Shutdown dialogs manager
void eclair_dialogs_shutdown(Eclair_Dialogs_Manager *dialogs_manager)
{
   if (!dialogs_manager)
      return;

   if (dialogs_manager->theme_job) ecore_job_del(dialogs_manager->theme_job);
   dialogs_manager->theme_job = NULL;
   free(dialogs_manager->pending_theme);
   dialogs_manager->pending_theme = NULL;
   if (dialogs_manager->theme_popup) evas_object_del(dialogs_manager->theme_popup);
   if (dialogs_manager->file_window) evas_object_del(dialogs_manager->file_window);
   if (dialogs_manager->playlist_window) evas_object_del(dialogs_manager->playlist_window);
   if (dialogs_manager->about_window) evas_object_del(dialogs_manager->about_window);
   eclair_menu_free(dialogs_manager->menu);
}

//Open the file chooser dialog to add files
void eclair_dialogs_open_fc_add_files(Eclair_Dialogs_Manager *dialogs_manager)
{
   _eclair_dialogs_file_open(dialogs_manager, 0);
}

//Open the file chooser dialog to load playlist
void eclair_dialogs_open_fc_load_playlist(Eclair_Dialogs_Manager *dialogs_manager)
{
   _eclair_dialogs_file_open(dialogs_manager, 1);
}

//Open the file chooser dialog to save the playlist
void eclair_dialogs_open_fc_save_playlist(Eclair_Dialogs_Manager *dialogs_manager)
{
   _eclair_dialogs_file_open(dialogs_manager, 2);
}

//Popup the eclair menu 
void eclair_dialogs_popup_menu(Eclair_Dialogs_Manager *dialogs_manager)
{
   if (dialogs_manager)
      eclair_menu_popup(dialogs_manager->menu);
}

//Open the playlist search window
void eclair_dialogs_search_window(Eclair_Dialogs_Manager *dialogs_manager)
{
   eclair_dialogs_playlist_window(dialogs_manager);
   if (dialogs_manager && dialogs_manager->playlist_search)
      elm_object_focus_set(dialogs_manager->playlist_search, EINA_TRUE);
}


//------------------------------
// Menu callbacks
//------------------------------

static void _eclair_dialogs_menu_on_invert_selection(Eclair_Menu_Item *item, void *data)
{
   Eclair *eclair;

   if ((eclair = data))
      eclair_playlist_container_invert_selection(eclair->playlist_container);
}

static void _eclair_dialogs_menu_on_remove_unselected(Eclair_Menu_Item *item, void *data)
{
   Eclair *eclair;

   if ((eclair = data))
      eclair_playlist_remove_unselected_media_files(&eclair->playlist);
}

static void _eclair_dialogs_menu_on_remove_all(Eclair_Menu_Item *item, void *data)
{
   Eclair *eclair;

   if ((eclair = data))
      eclair_playlist_empty(&eclair->playlist);
}

static void _eclair_dialogs_menu_on_playlist_window(Eclair_Menu_Item *item, void *data)
{
   Eclair *eclair = data;
   if (eclair) eclair_dialogs_playlist_window(&eclair->dialogs_manager);
}

/* Elementary windows opened by the player menu. */
static Evas_Object *_eclair_dialogs_window(Eclair_Dialogs_Manager *manager, const char *name, const char *title)
{
   Evas_Object *win = elm_win_util_dialog_add(manager->eclair->gui_window ? manager->eclair->gui_window->window : NULL, name, title);
   if (!win) return NULL;
   elm_win_autodel_set(win, EINA_TRUE);
   double profile = elm_config_scale_get();
   elm_object_scale_set(win, eclair_scale_get() / (profile > 0 ? profile : 1));
   evas_object_resize(win, eclair_scale_pixels(780), eclair_scale_pixels(520));
   {  /* CENTER-DIALOG: place it over the main window before it is mapped */
      Evas_Object *parent = manager->eclair->gui_window ? manager->eclair->gui_window->window : NULL;
      if (parent) {
         int px = 0, py = 0, pw = 0, ph = 0, sx = 0, sy = 0, sw = 0, sh = 0;
         int dw = eclair_scale_pixels(780), dh = eclair_scale_pixels(520);
         elm_win_screen_position_get(parent, &px, &py);
         evas_object_geometry_get(parent, NULL, NULL, &pw, &ph);
         elm_win_screen_size_get(parent, &sx, &sy, &sw, &sh);
         if (pw > 0 && ph > 0) {
            int nx = px + (pw - dw) / 2, ny = py + (ph - dh) / 2;
            if (sw > 0 && nx + dw > sx + sw) nx = sx + sw - dw;
            if (sh > 0 && ny + dh > sy + sh) ny = sy + sh - dh;
            if (nx < sx) nx = sx;
            if (ny < sy) ny = sy;
            evas_object_move(win, nx, ny);
         }
      }
   }
   return win;
}

static Evas_Object *_eclair_dialogs_box(Evas_Object *parent, Eina_Bool horizontal)
{
   Evas_Object *box = elm_box_add(parent);
   elm_box_horizontal_set(box, horizontal);
   if (horizontal) {
      elm_box_align_set(box, 0.5, 0.5);
      elm_box_homogeneous_set(box, EINA_TRUE);
   }
   elm_box_padding_set(box, eclair_scale_pixels(6), eclair_scale_pixels(6));
   evas_object_size_hint_weight_set(box, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(box, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_show(box);
   return box;
}

static Evas_Object *_eclair_dialogs_button(Evas_Object *box, const char *label, Evas_Smart_Cb callback, void *data)
{
   Evas_Object *button = elm_button_add(box);
   elm_object_text_set(button, label);
   evas_object_size_hint_weight_set(button, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(button, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_pack_end(box, button);
   evas_object_smart_callback_add(button, "clicked", callback, data);
   evas_object_show(button);
   return button;
}

static void _eclair_dialogs_about_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   manager->about_window = NULL;
}

static void _eclair_dialogs_about_close(void *data, Evas_Object *obj, void *event)
{
   evas_object_del(data);
}

void eclair_dialogs_about_window(Eclair_Dialogs_Manager *manager)
{
   if (!manager || !manager->eclair) return;
   if (manager->about_window) { elm_win_activate(manager->about_window); return; }
   Evas_Object *win = _eclair_dialogs_window(manager, "eclair-about", "About Eclair");
   if (!win) return;
   evas_object_size_hint_min_set(win, eclair_scale_pixels(400), eclair_scale_pixels(420));
   manager->about_window = win;
   evas_object_event_callback_add(win, EVAS_CALLBACK_DEL, _eclair_dialogs_about_deleted, manager);
   const char *theme = manager->eclair->gui_theme_file;
   eclair_ui_theme_apply(win, theme);
   Evas_Object *box = _eclair_dialogs_box(win, EINA_FALSE);
   if (theme && edje_file_group_exists(theme, "eclair/about")) {
      Evas_Object *frame = elm_layout_add(win);
      elm_layout_file_set(frame, theme, "eclair/about");
      evas_object_name_set(frame, "about-frame");
      elm_object_part_text_set(frame, "version", "VERSION " VERSION "  /  BUILT WITH EFL");
      evas_object_size_hint_weight_set(frame, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
      elm_win_resize_object_add(win, frame);
      elm_object_part_content_set(frame, "eclair.content", box);
      evas_object_show(frame);
   } else elm_win_resize_object_add(win, box);
   Evas_Object *scroll = elm_scroller_add(win);
   elm_object_style_set(scroll, "eclair-about");
   elm_scroller_policy_set(scroll, ELM_SCROLLER_POLICY_OFF, ELM_SCROLLER_POLICY_AUTO);
   evas_object_size_hint_weight_set(scroll, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(scroll, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_pack_end(box, scroll);
   Evas_Object *credits = elm_label_add(win);
   evas_object_name_set(credits, "about-credits");
   elm_label_line_wrap_set(credits, ELM_WRAP_WORD);
   evas_object_size_hint_weight_set(credits, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(credits, EVAS_HINT_FILL, 0.0);
   elm_object_text_set(credits,
      "<align=center>A little music. A little character.<br/>"
      "Music and video, powered by Enlightenment Foundation Libraries.<br/><br/>"
      "<b>Simon Treny (MoOm)</b><br/>Original lead developer · simon.treny@free.fr<br/><br/>"
      "<b>vko</b><br/>Original build-system maintainer · vkoeppel@gmail.com<br/><br/>"
      "<b>Alastair Poole</b><br/>Modernisation and maintenance · EFL janitor<br/>netstar@netstar.im<br/><br/>"
      "Copyright © 2005 Simon TRENY and various contributors.<br/>"
      "Copyright © 2026 Alastair Poole.<br/>"
      "With thanks to everyone who has contributed to Eclair.<br/><br/>"
      "Released under the permissive license in COPYING.<br/>"
      "Eclair " VERSION "</align>");
   elm_object_content_set(scroll, credits);
   evas_object_show(credits);
   evas_object_show(scroll);
   Evas_Object *close = _eclair_dialogs_button(box, "Close", _eclair_dialogs_about_close, win);
   evas_object_name_set(close, "about-close");
   evas_object_resize(win, eclair_scale_pixels(480), eclair_scale_pixels(600));
   evas_object_show(win);
}

static void _eclair_dialogs_menu_on_about(Eclair_Menu_Item *item, void *data)
{
   eclair_dialogs_about_window(data);
}

/* DEFER-SHOW: paint a cheap first frame, then reveal the heavy content. */
static void _eclair_dialogs_reveal(void *data, Evas *evas, void *event)
{
   evas_event_callback_del_full(evas, EVAS_CALLBACK_RENDER_POST, _eclair_dialogs_reveal, data);
   evas_object_show(data);
}

static void _eclair_dialogs_show_deferred(Evas_Object *win, Evas_Object *content)
{
   evas_object_hide(content);
   evas_event_callback_add(evas_object_evas_get(win), EVAS_CALLBACK_RENDER_POST, _eclair_dialogs_reveal, content);
   evas_object_show(win);
}

static void _eclair_dialogs_file_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   manager->file_window = manager->file_selector = manager->file_error = NULL;
}

/* PLAYLIST-OPS: tracks ticked by the user. */
static Eina_Bool _eclair_dialogs_any_selected(Eclair_Playlist *playlist)
{
   Eina_List *l;
   Eclair_Media_File *track;
   EINA_LIST_FOREACH(playlist->playlist, l, track)
      if (track && track->selected) return EINA_TRUE;
   return EINA_FALSE;
}

/* Save only the ticked tracks; with nothing ticked, save the whole list. */
static Eina_Bool _eclair_dialogs_save_tracks(Eclair_Playlist *playlist, const char *path)
{
   Eina_List *l;
   Eclair_Media_File *track;
   FILE *file;
   if (!_eclair_dialogs_any_selected(playlist)) return eclair_playlist_save(playlist, path);
   if (!(file = fopen(path, "wt"))) return EINA_FALSE;
   EINA_LIST_FOREACH(playlist->playlist, l, track) {
      if (!track || !track->selected || !track->path || !*track->path) continue;
      if (fprintf(file, "%s\n", track->path) < 0) { fclose(file); return EINA_FALSE; }
   }
   return fclose(file) == 0;
}

static Eina_Bool _eclair_dialogs_save(Eclair_Dialogs_Manager *manager, const char *path)
{
   if (!_eclair_dialogs_save_tracks(&manager->eclair->playlist, path)) {
      elm_object_text_set(manager->file_error, "Unable to save the playlist. Check the destination and permissions.");
      return EINA_FALSE;
   }
   evas_object_del(manager->file_window);
   return EINA_TRUE;
}

static void _eclair_dialogs_popup_cancel(void *data, Evas_Object *obj, void *event)
{
   evas_object_del(data);
}

static void _eclair_dialogs_saved_path_free(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   free(evas_object_data_get(obj, "save_path"));
}

static void _eclair_dialogs_overwrite(void *data, Evas_Object *obj, void *event)
{
   Evas_Object *popup = data;
   Eclair_Dialogs_Manager *manager = evas_object_data_get(popup, "manager");
   if (!_eclair_dialogs_save(manager, evas_object_data_get(popup, "save_path")))
      evas_object_del(popup);
}

/* PLAYLIST-OPS: loading a playlist replaces the current list. */
static Eina_Bool _eclair_dialogs_load_replace(Eclair_Dialogs_Manager *manager, const char *path)
{
   FILE *probe;
   if (ecore_file_is_dir(path) || !(probe = fopen(path, "r"))) return EINA_FALSE;
   fclose(probe);
   eclair_stop(manager->eclair);
   eclair_playlist_empty(&manager->eclair->playlist);
   {  /* UPDATE-PLAYLIST: remember which saved playlist is open */
      const char *dot = strrchr(path, '.');
      eclair_config_set_prop_string(&manager->eclair->config, "playlist", "active",
                                    dot && (!strcasecmp(dot, ".m3u") || !strcasecmp(dot, ".m3u8")) ? path : "");
   }
   return eclair_playlist_add_m3u(&manager->eclair->playlist, (char *)path, EINA_TRUE, EINA_FALSE);
}

static void _eclair_dialogs_file_done(void *data, Evas_Object *selector, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   const char *path = event;
   if (!path) { evas_object_del(manager->file_window); return; }
   if (manager->file_action == 3) {
      if (!eclair_theme_valid(path)) {
         elm_object_text_set(manager->file_error, "Choose a player .edj with eclair_main_body and eclair_playlist_entry groups.");
         return;
      }
      _eclair_dialogs_theme_queue(manager, path);
      evas_object_del(manager->file_window);
      return;
   }
   if (manager->file_action == 2) {
      if (ecore_file_exists(path)) {
         Evas_Object *popup = elm_popup_add(manager->file_window);
         elm_object_part_text_set(popup, "title,text", "Replace playlist?");
         elm_object_text_set(popup, "This file already exists. Replace it with the current playlist?");
         evas_object_data_set(popup, "manager", manager);
         evas_object_data_set(popup, "save_path", strdup(path));
         evas_object_event_callback_add(popup, EVAS_CALLBACK_DEL, _eclair_dialogs_saved_path_free, NULL);
         Evas_Object *replace = elm_button_add(popup), *cancel = elm_button_add(popup);
         elm_object_text_set(replace, "Replace");
         elm_object_text_set(cancel, "Cancel");
         evas_object_smart_callback_add(replace, "clicked", _eclair_dialogs_overwrite, popup);
         evas_object_smart_callback_add(cancel, "clicked", _eclair_dialogs_popup_cancel, popup);
         elm_object_part_content_set(popup, "button1", replace);
         elm_object_part_content_set(popup, "button2", cancel);
         evas_object_show(popup);
      } else _eclair_dialogs_save(manager, path);
      return;
   }
   if (manager->file_action == 1) {
      if (!_eclair_dialogs_load_replace(manager, path)) {
         elm_object_text_set(manager->file_error, "Unable to read this M3U playlist. Choose a readable playlist file.");
         return;
      }
   } else {
      const Eina_List *paths = elm_fileselector_selected_paths_get(selector), *l;
      const char *selected;
      if (paths) {
         EINA_LIST_FOREACH(paths, l, selected)
            eclair_playlist_add_uri(&manager->eclair->playlist, (char *)selected, EINA_FALSE, EINA_FALSE);
      } else eclair_playlist_add_uri(&manager->eclair->playlist, (char *)path, EINA_FALSE, EINA_FALSE);
      eclair_playlist_container_update(manager->eclair->playlist_container);
   }
   manager->playlist_signature = 0;
   evas_object_del(manager->file_window);
}

static void _eclair_dialogs_file_open(Eclair_Dialogs_Manager *manager, int action)
{
   if (!manager || !manager->eclair) return;
   if (manager->file_window) evas_object_del(manager->file_window);
   const char *titles[] = {"Add media files", "Load M3U playlist", "Save M3U playlist", "Choose a custom player theme"};
   const char *title = titles[action];
   if (action == 2 && _eclair_dialogs_any_selected(&manager->eclair->playlist)) /* PLAYLIST-OPS */
      title = "Save selected tracks as M3U playlist";
   Evas_Object *win = _eclair_dialogs_window(manager, "eclair-files", title);
   if (!win) return;
   manager->file_window = win;
   manager->file_action = action;
   evas_object_event_callback_add(win, EVAS_CALLBACK_DEL, _eclair_dialogs_file_deleted, manager);
   Evas_Object *box = _eclair_dialogs_box(win, EINA_FALSE);
   elm_win_resize_object_add(win, box);
   Evas_Object *selector = elm_fileselector_add(win);
   manager->file_selector = selector;
   elm_fileselector_is_save_set(selector, action == 2);
   elm_fileselector_multi_select_set(selector, action == 0);
   const char *home_dir = getenv("HOME");
   elm_fileselector_path_set(selector, home_dir ? home_dir : "/");
   if (action == 2) elm_fileselector_current_name_set(selector, "playlist.m3u");
   evas_object_size_hint_weight_set(selector, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(selector, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_pack_end(box, selector);
   evas_object_smart_callback_add(selector, "done", _eclair_dialogs_file_done, manager);
   evas_object_show(selector);
   manager->file_error = elm_label_add(win);
   elm_box_pack_end(box, manager->file_error);
   evas_object_show(manager->file_error);
   evas_object_resize(win, eclair_scale_pixels(780), eclair_scale_pixels(520));
   _eclair_dialogs_show_deferred(win, box); /* DEFER-SHOW */
}

typedef struct {
   Eclair_Dialogs_Manager *manager;
   Eclair_Media_File *track;
   char *path;
   Eina_Bool selected;
   Elm_Object_Item *item;
} Eclair_Playlist_Row;

/* Validate identity against the live playlist before touching asynchronous rows. */
static Eclair_Media_File *_eclair_dialogs_track(Eclair_Playlist_Row *row)
{
   Eina_List *l;
   Eclair_Media_File *file;
   EINA_LIST_FOREACH(row->manager->eclair->playlist.playlist, l, file)
      if (file == row->track && file->path && !strcmp(file->path, row->path)) return file;
   return NULL;
}

static char *_eclair_dialogs_row_text(void *data, Evas_Object *obj, const char *part)
{
   Eclair_Playlist_Row *row = data;
   Eclair_Media_File *track = _eclair_dialogs_track(row);
   if (!track || strcmp(part, "elm.text")) return NULL;
   char *title = eclair_utils_mediafile_to_artist_title_string(track);
   return title ? title : strdup(track->path ? track->path : "Media");
}

static void _eclair_dialogs_row_selected(void *data, Evas_Object *obj, void *event)
{
   Eclair_Playlist_Row *row = data;
   Eclair_Media_File *track = _eclair_dialogs_track(row);
   if (track) {
      row->selected = track->selected = elm_check_state_get(obj);
      elm_genlist_item_fields_update(row->item, NULL, ELM_GENLIST_ITEM_FIELD_STATE);
      eclair_playlist_container_update(row->manager->eclair->playlist_container);
   }
}

static Eina_Bool _eclair_dialogs_row_state(void *data, Evas_Object *obj, const char *part)
{
   Eclair_Playlist_Row *row = data;
   Eclair_Media_File *track = _eclair_dialogs_track(row);
   return track && !strcmp(part, "chosen") && track->selected;
}

static Evas_Object *_eclair_dialogs_row_content(void *data, Evas_Object *obj, const char *part)
{
   Eclair_Playlist_Row *row = data;
   Eclair_Media_File *track = _eclair_dialogs_track(row);
   if (!track || strcmp(part, "elm.swallow.icon")) return NULL;
   Evas_Object *check = elm_check_add(obj);
   elm_check_state_set(check, track->selected);
   elm_object_access_info_set(check, "Select track");
   evas_object_propagate_events_set(check, EINA_FALSE);
   evas_object_smart_callback_add(check, "changed", _eclair_dialogs_row_selected, row);
   return check;
}

static void _eclair_dialogs_row_free(void *data, Evas_Object *obj)
{
   Eclair_Playlist_Row *row = data;
   free(row->path);
   free(row);
}

static Eina_Bool _eclair_dialogs_contains(const char *text, const char *query)
{
   if (!query || !*query) return EINA_TRUE;
   if (!text) return EINA_FALSE;
   for (; *text; text++) if (!strncasecmp(text, query, strlen(query))) return EINA_TRUE;
   return EINA_FALSE;
}

static unsigned long _eclair_dialogs_hash(unsigned long hash, const char *text)
{
   if (text) for (; *text; text++) hash = hash * 33 + (unsigned char)*text;
   return hash;
}

static Eina_Bool _eclair_dialogs_playlist_refresh(void *data)
{
   Eclair_Dialogs_Manager *manager = data;
   Eclair *app = manager->eclair;
   Eina_List *l;
   Eclair_Media_File *track;
   unsigned long signature = 5381;
   unsigned long meta = 5381; /* POLISH-1 */
   signature = _eclair_dialogs_hash(signature, elm_entry_entry_get(manager->playlist_search));
   EINA_LIST_FOREACH(app->playlist.playlist, l, track) {
      signature = _eclair_dialogs_hash(signature, track->path);
      meta = _eclair_dialogs_hash(meta, track->artist);
      meta = _eclair_dialogs_hash(meta, track->title);
      signature = signature * 33 + (uintptr_t)track;
   }
   /* Tag updates only refresh the row texts; the list is rebuilt when tracks,
    * order or the search filter change. */
   unsigned long old_meta = (unsigned long)(uintptr_t)evas_object_data_get(manager->playlist_rows, "meta-sig");
   Eina_Bool meta_changed = meta != old_meta;
   const char *filter_text = elm_entry_entry_get(manager->playlist_search);
   Eina_Bool rebuild = signature != manager->playlist_signature || (meta_changed && filter_text && *filter_text);
   evas_object_data_set(manager->playlist_rows, "meta-sig", (void *)(uintptr_t)meta);
   manager->playlist_signature = signature;
   Elm_Genlist_Item_Class *item_class = NULL;
   if (rebuild) {
      elm_genlist_clear(manager->playlist_rows);
      item_class = elm_genlist_item_class_new();
      item_class->item_style = "default";
      item_class->func.text_get = _eclair_dialogs_row_text;
      item_class->func.content_get = _eclair_dialogs_row_content;
      item_class->func.state_get = _eclair_dialogs_row_state;
      item_class->func.del = _eclair_dialogs_row_free;
   } else {
      /* Updating selection must not rebuild the list or jump its scroll position. */
      for (Elm_Object_Item *item = elm_genlist_first_item_get(manager->playlist_rows);
           item; item = elm_genlist_item_next_get(item)) {
         Eclair_Playlist_Row *row = elm_object_item_data_get(item);
         track = _eclair_dialogs_track(row);
         if (track && meta_changed)
            elm_genlist_item_fields_update(item, "elm.text", ELM_GENLIST_ITEM_FIELD_TEXT);
         if (track && row->selected != track->selected) {
            row->selected = track->selected;
            elm_genlist_item_fields_update(item, "elm.swallow.icon", ELM_GENLIST_ITEM_FIELD_CONTENT);
            elm_genlist_item_fields_update(item, NULL, ELM_GENLIST_ITEM_FIELD_STATE);
         }
      }
   }
   char *query = elm_entry_markup_to_utf8(elm_entry_entry_get(manager->playlist_search));
   unsigned int visible = 0, selected = 0, total = 0;
   EINA_LIST_FOREACH(app->playlist.playlist, l, track) {
      total++;
      if (track->selected) selected++;
      char *title = eclair_utils_mediafile_to_artist_title_string(track);
      const char *name = title ? title : track->path;
      if (!_eclair_dialogs_contains(name, query) && !_eclair_dialogs_contains(track->path, query)) { free(title); continue; }
      visible++;
      if (rebuild) {
         Eclair_Playlist_Row *row = calloc(1, sizeof(*row));
         row->manager = manager;
         row->track = track;
         row->path = strdup(track->path ? track->path : "");
         row->selected = track->selected;
         Elm_Object_Item *item = elm_genlist_item_append(manager->playlist_rows, item_class,
            row, NULL, ELM_GENLIST_ITEM_NONE, NULL, NULL);
         row->item = item;
         elm_object_item_tooltip_text_set(item, row->path);
      }
      free(title);
   }
   if (item_class) elm_genlist_item_class_free(item_class);
   char status[128];
   snprintf(status, sizeof(status), "%u of %u tracks shown, %u selected", visible, total, selected);
   elm_object_text_set(manager->playlist_status, status);
   free(query);
   return ECORE_CALLBACK_RENEW;
}

static void _eclair_dialogs_query_changed(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   /* UPDATE-PLAYLIST: the selection is kept while the search changes */
   manager->playlist_signature = 0;
   _eclair_dialogs_playlist_refresh(manager);
}

static void _eclair_dialogs_playlist_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   if (manager->playlist_refresh) ecore_timer_del(manager->playlist_refresh);
   manager->playlist_refresh = NULL;
   manager->playlist_window = manager->playlist_rows = manager->playlist_search = manager->playlist_status = NULL;
}

/* PLAYLIST-OPS: the user's music folder (XDG_MUSIC_DIR, then ~/Música, ~/Music). */
static char *_eclair_dialogs_music_dir(void)
{
   const char *home = getenv("HOME"), *config = getenv("XDG_CONFIG_HOME");
   char buf[1024], line[1024], *dir = NULL;
   FILE *file;
   if (!home) return NULL;
   if (config && *config) snprintf(buf, sizeof(buf), "%s/user-dirs.dirs", config);
   else snprintf(buf, sizeof(buf), "%s/.config/user-dirs.dirs", home);
   if ((file = fopen(buf, "r"))) {
      while (fgets(line, sizeof(line), file)) {
         char *p = line, *end;
         if (strncmp(p, "XDG_MUSIC_DIR=", 14)) continue;
         p += 14;
         if (*p == '"') p++;
         if (!(end = strchr(p, '"'))) continue;
         *end = 0;
         if (!strncmp(p, "$HOME", 5)) snprintf(buf, sizeof(buf), "%s%s", home, p + 5);
         else snprintf(buf, sizeof(buf), "%s", p);
         if (ecore_file_is_dir(buf)) dir = strdup(buf);
         break;
      }
      fclose(file);
   }
   if (!dir) {
      const char *names[] = {"M\xc3\xbasica", "Music", "m\xc3\xbasica", "music"};
      for (unsigned int i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
         snprintf(buf, sizeof(buf), "%s/%s", home, names[i]);
         if (ecore_file_is_dir(buf)) return strdup(buf);
      }
   }
   return dir;
}

static void _eclair_dialogs_native_all_music(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   char *dir = _eclair_dialogs_music_dir();
   if (!dir) { eclair_dialogs_open_fc_add_files(manager); return; }
   eclair_stop(manager->eclair);
   eclair_playlist_empty(&manager->eclair->playlist);
   eclair_playlist_add_dir(&manager->eclair->playlist, dir, EINA_TRUE, EINA_FALSE);
   free(dir);
   manager->playlist_signature = 0;
   _eclair_dialogs_playlist_refresh(manager);
}
static void _eclair_dialogs_native_add(void *data, Evas_Object *obj, void *event) { eclair_dialogs_open_fc_add_files(data); }
/* PLAYLIST-MENU: named playlists in ~/.config/eclair/playlist */
static char *_eclair_dialogs_playlist_dir(void)
{
   const char *config = getenv("XDG_CONFIG_HOME"), *home = getenv("HOME");
   char buf[1024];
   if (config && *config) snprintf(buf, sizeof(buf), "%s/eclair/playlist", config);
   else if (home && *home) snprintf(buf, sizeof(buf), "%s/.config/eclair/playlist", home);
   else return NULL;
   return strdup(buf);
}

static Eina_Bool _eclair_dialogs_is_m3u(const char *name)
{
   const char *dot = strrchr(name, '.');
   return dot && (!strcasecmp(dot, ".m3u") || !strcasecmp(dot, ".m3u8"));
}

typedef struct {
   Eclair_Dialogs_Manager *manager;
   Evas_Object *popup, *entry;
   Eina_Bool confirm_replace;
} Eclair_Save_Popup;

static void _eclair_save_popup_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   free(data);
}

static void _eclair_save_popup_cancel(void *data, Evas_Object *obj, void *event)
{
   Eclair_Save_Popup *save = data;
   evas_object_del(save->popup);
}

static void _eclair_save_popup_changed(void *data, Evas_Object *obj, void *event)
{
   Eclair_Save_Popup *save = data;
   if (!save->confirm_replace) return;
   save->confirm_replace = EINA_FALSE;
   elm_object_part_text_set(save->popup, "title,text", "Save playlist");
}

static void _eclair_save_popup_ok(void *data, Evas_Object *obj, void *event)
{
   Eclair_Save_Popup *save = data;
   char *text = elm_entry_markup_to_utf8(elm_entry_entry_get(save->entry));
   char name[160] = "", path[1400];
   char *dir;
   size_t n = 0;
   const char *p = text ? text : "";

   while (*p == ' ' || *p == '.') p++;
   for (; *p && n < sizeof(name) - 1; p++) {
      if ((unsigned char)*p < 32) continue;
      name[n++] = (*p == '/' || *p == '\\') ? '-' : *p;
   }
   while (n > 0 && name[n - 1] == ' ') name[--n] = 0;
   free(text);
   if (n > 5 && _eclair_dialogs_is_m3u(name)) {
      char *dot = strrchr(name, '.');
      *dot = 0;
      n = strlen(name);
   }
   if (!n) {
      elm_object_part_text_set(save->popup, "title,text", "Type a name for the playlist");
      return;
   }
   if (!(dir = _eclair_dialogs_playlist_dir())) return;
   ecore_file_mkpath(dir);
   snprintf(path, sizeof(path), "%s/%s.m3u", dir, name);
   free(dir);
   if (ecore_file_exists(path) && !save->confirm_replace) {
      save->confirm_replace = EINA_TRUE;
      elm_object_part_text_set(save->popup, "title,text", "Already exists: press Save to replace it");
      return;
   }
   if (!_eclair_dialogs_save_tracks(&save->manager->eclair->playlist, path)) {
      elm_object_part_text_set(save->popup, "title,text", "Unable to save: check permissions");
      return;
   }
   if (!_eclair_dialogs_any_selected(&save->manager->eclair->playlist)) /* UPDATE-PLAYLIST: the whole queue is now this playlist */
      eclair_config_set_prop_string(&save->manager->eclair->config, "playlist", "active", path);
   evas_object_del(save->popup);
}

void eclair_dialogs_save_popup(Eclair_Dialogs_Manager *manager, Evas_Object *parent)
{
   Eclair_Save_Popup *save;
   Evas_Object *button;
   if (!manager || !manager->eclair || !manager->eclair->gui_window) return;
   if (!parent) parent = manager->eclair->gui_window->window; /* SAVE-IN-EDITOR */
   if (!(save = calloc(1, sizeof(*save)))) return;
   save->manager = manager;
   save->popup = elm_popup_add(parent);
   evas_object_event_callback_add(save->popup, EVAS_CALLBACK_DEL, _eclair_save_popup_deleted, save);
   elm_object_part_text_set(save->popup, "title,text", "Save playlist");
   save->entry = elm_entry_add(save->popup);
   elm_entry_single_line_set(save->entry, EINA_TRUE);
   elm_entry_scrollable_set(save->entry, EINA_TRUE);
   elm_object_part_text_set(save->entry, "guide", _eclair_dialogs_any_selected(&manager->eclair->playlist) ?
                            "Name for the selected tracks" : "Playlist name");
   evas_object_size_hint_weight_set(save->entry, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(save->entry, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_smart_callback_add(save->entry, "activated", _eclair_save_popup_ok, save);
   evas_object_smart_callback_add(save->entry, "changed,user", _eclair_save_popup_changed, save);
   elm_object_content_set(save->popup, save->entry);
   button = elm_button_add(save->popup);
   elm_object_text_set(button, "Save");
   evas_object_smart_callback_add(button, "clicked", _eclair_save_popup_ok, save);
   elm_object_part_content_set(save->popup, "button1", button);
   button = elm_button_add(save->popup);
   elm_object_text_set(button, "Cancel");
   evas_object_smart_callback_add(button, "clicked", _eclair_save_popup_cancel, save);
   elm_object_part_content_set(save->popup, "button2", button);
   evas_object_show(save->popup);
   elm_object_focus_set(save->entry, EINA_TRUE);
}

/* PLAYLISTS-FILTER: saved playlists sorted A-Z (accent/case-insensitive) with a live search.
 * The same window, opened from the player button, adds the current song to a playlist. */
typedef struct {
   char *path, *label, *key;
} Eclair_Plist_Item;

typedef struct {
   Eclair_Plist_Item *item;
   Evas_Object *line;
} Eclair_Plist_Row;

typedef struct {
   Eclair_Dialogs_Manager *manager;
   Evas_Object *popup, *entry;
} Eclair_New_Plist;

static Evas_Object *_load_win;
static Evas_Object *_load_list;
static Evas_Object *_load_search;
static Eclair_Dialogs_Manager *_load_manager;
static Eina_List *_load_items;
static int _load_count;
static Eina_Bool _load_adding;
static Eina_List *_load_tracks; /* EDITOR-ADD: song paths to add (owned) */
static char *_load_title;
static Eina_Bool _load_from_editor;

/* Lowercase, accents removed; n-tilde sorts right after n (Spanish order). */
static char *_eclair_dialogs_fold(const char *text)
{
   static const char table[] = "aaaaaa.ceeeeiiii.Nooooo.ouuuuy..aaaaaa.ceeeeiiii.Nooooo.ouuuuy.y";
   size_t len = text ? strlen(text) : 0;
   char *out = malloc(len + 1), *w = out;
   const unsigned char *p = (const unsigned char *)(text ? text : "");

   if (!out) return NULL;
   while (*p) {
      if (p[0] == 0xC3 && p[1] >= 0x80 && p[1] <= 0xBF && table[p[1] - 0x80] != '.') {
         char c = table[p[1] - 0x80];
         if (c == 'N') { *w++ = 'n'; *w++ = 0x7f; }
         else *w++ = c;
         p += 2;
      } else if (*p < 0x80) {
         *w++ = tolower(*p++);
      } else {
         *w++ = *p++;
      }
   }
   *w = 0;
   return out;
}

static int _eclair_plist_item_cmp(const void *a, const void *b)
{
   const Eclair_Plist_Item *x = a, *y = b;
   int r = strcmp(x->key, y->key);
   return r ? r : strcmp(x->label, y->label);
}

static void _eclair_plist_item_free(Eclair_Plist_Item *item)
{
   free(item->path);
   free(item->label);
   free(item->key);
   free(item);
}

static void _eclair_plist_items_load(void)
{
   char *dir = _eclair_dialogs_playlist_dir(), *name;
   Eina_List *files = dir ? ecore_file_ls(dir) : NULL;

   EINA_LIST_FREE(files, name) {
      if (_eclair_dialogs_is_m3u(name)) {
         char full[1400], *dot;
         Eclair_Plist_Item *item = calloc(1, sizeof(*item));
         if (item) {
            snprintf(full, sizeof(full), "%s/%s", dir, name);
            item->path = strdup(full);
            item->label = strdup(name);
            if ((dot = strrchr(item->label, '.'))) *dot = 0;
            item->key = _eclair_dialogs_fold(item->label);
            if (item->path && item->label && item->key)
               _load_items = eina_list_append(_load_items, item);
            else
               _eclair_plist_item_free(item);
         }
      }
      free(name);
   }
   free(dir);
   _load_items = eina_list_sort(_load_items, 0, _eclair_plist_item_cmp);
}

static void _eclair_load_window_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   Eclair_Plist_Item *item;
   char *track_path;
   EINA_LIST_FREE(_load_items, item) _eclair_plist_item_free(item);
   EINA_LIST_FREE(_load_tracks, track_path) free(track_path);
   free(_load_title);
   _load_title = NULL;
   _load_from_editor = EINA_FALSE;
   _load_win = _load_list = _load_search = NULL;
   _load_manager = NULL;
   _load_count = 0;
   _load_adding = EINA_FALSE;
}

static void _eclair_load_window_job(void *data)
{
   if (_load_win && _load_win == data) evas_object_del(_load_win);
}

static void _eclair_load_window_close_cb(void *data, Evas_Object *obj, void *event)
{
   if (_load_win) ecore_job_add(_eclair_load_window_job, _load_win);
}

static void _eclair_plist_row_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   free(data);
}

static void _eclair_plist_add_placeholder(Eina_Bool filtered)
{
   Evas_Object *label = elm_label_add(_load_list);
   elm_object_text_set(label, filtered ? "No playlists match" : "No saved playlists");
   evas_object_size_hint_weight_set(label, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(label, 0.5, 0.5);
   evas_object_size_hint_padding_set(label, 0, 0, 24, 24);
   elm_box_pack_end(_load_list, label);
   evas_object_show(label);
}

/* Short message over the main window. */
static void _eclair_dialogs_notice_job(void *data)
{
   evas_object_del(data);
}

static void _eclair_dialogs_notice_timeout(void *data, Evas_Object *obj, void *event)
{
   ecore_job_add(_eclair_dialogs_notice_job, obj);
}

static void _eclair_dialogs_notice_on(Evas_Object *parent, const char *text)
{
   Evas_Object *popup;
   if (!parent) return;
   popup = elm_popup_add(parent);
   elm_object_text_set(popup, text);
   elm_popup_timeout_set(popup, 2.0);
   evas_object_smart_callback_add(popup, "timeout", _eclair_dialogs_notice_timeout, NULL);
   evas_object_show(popup);
}

/* Over the editor when the chooser was opened from there, otherwise over the player. */
static void _eclair_dialogs_notice(Eclair_Dialogs_Manager *manager, const char *text)
{
   if (!manager || !manager->eclair) return;
   if (_load_from_editor && manager->playlist_window)
      _eclair_dialogs_notice_on(manager->playlist_window, text);
   else if (manager->eclair->gui_window)
      _eclair_dialogs_notice_on(manager->eclair->gui_window->window, text);
}

/* 1 = added, 0 = it was already there, -1 = could not write */
static int _eclair_dialogs_append_track(const char *m3u, const char *track)
{
   FILE *file;
   char line[4096];
   Eina_Bool needs_newline = EINA_FALSE;

   if ((file = fopen(m3u, "rb"))) {
      while (fgets(line, sizeof(line), file)) {
         size_t n = strlen(line);
         needs_newline = !(n && line[n - 1] == '\n');
         while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
         if (!strcmp(line, track)) {
            fclose(file);
            return 0;
         }
      }
      fclose(file);
   }
   if (!(file = fopen(m3u, "ab"))) return -1;
   if (needs_newline) fputc('\n', file);
   if (fprintf(file, "%s\n", track) < 0) {
      fclose(file);
      return -1;
   }
   return fclose(file) == 0 ? 1 : -1;
}

static void _eclair_dialogs_add_report(Eclair_Dialogs_Manager *manager, const char *m3u, Eina_List *tracks, const char *label)
{
   char text[1024];
   const char *track;
   Eina_List *l;
   int added = 0, present = 0, failed = 0;

   EINA_LIST_FOREACH(tracks, l, track) {
      int result = _eclair_dialogs_append_track(m3u, track);
      if (result > 0) added++;
      else if (result == 0) present++;
      else failed++;
   }
   if (failed)
      snprintf(text, sizeof(text), "Could not write \"%s\"", label);
   else if (added == 1)
      snprintf(text, sizeof(text), "Added to \"%s\"", label);
   else if (added > 1)
      snprintf(text, sizeof(text), "Added %d songs to \"%s\"", added, label);
   else if (present == 1)
      snprintf(text, sizeof(text), "Already in \"%s\"", label);
   else
      snprintf(text, sizeof(text), "All songs already in \"%s\"", label);
   _eclair_dialogs_notice(manager, text);
}

static void _eclair_plist_pick(void *data, Evas_Object *obj, void *event)
{
   Eclair_Plist_Row *row = data;
   Eclair_Dialogs_Manager *manager = _load_manager;
   if (!manager || !manager->eclair) return;
   if (_load_adding) {
      char *path = strdup(row->item->path), *label = strdup(row->item->label);
      if (path && label) _eclair_dialogs_add_report(manager, path, _load_tracks, label);
      _eclair_load_window_close_cb(NULL, NULL, NULL);
      free(path);
      free(label);
      return;
   }
   _eclair_dialogs_load_replace(manager, row->item->path);
   manager->playlist_signature = 0;
   _eclair_load_window_close_cb(NULL, NULL, NULL);
}

static void _eclair_plist_populate(void);

static void _eclair_plist_confirm_close(void *data, Evas_Object *obj, void *event)
{
   evas_object_del(evas_object_data_get(obj, "popup"));
}

static void _eclair_plist_confirm_delete(void *data, Evas_Object *obj, void *event)
{
   Eclair_Plist_Row *row = data;
   Eclair_Plist_Item *item = row->item;
   Evas_Object *popup = evas_object_data_get(obj, "popup");
   if (item->path) ecore_file_unlink(item->path);
   evas_object_del(popup);
   _load_items = eina_list_remove(_load_items, item);
   _eclair_plist_item_free(item);
   _eclair_plist_populate(); /* rebuilds the rows; "row" is gone after this */
}

static void _eclair_plist_delete_clicked(void *data, Evas_Object *obj, void *event)
{
   Eclair_Plist_Row *row = data;
   Evas_Object *popup, *cancel, *del;
   char text[512];
   if (!_load_win) return;
   popup = elm_popup_add(_load_win);
   snprintf(text, sizeof(text), "Delete the playlist \"%s\"?", row->item->label);
   elm_object_part_text_set(popup, "title,text", "Delete playlist");
   elm_object_text_set(popup, text);
   cancel = elm_button_add(popup);
   elm_object_text_set(cancel, "Cancel");
   evas_object_data_set(cancel, "popup", popup);
   evas_object_smart_callback_add(cancel, "clicked", _eclair_plist_confirm_close, NULL);
   elm_object_part_content_set(popup, "button1", cancel);
   del = elm_button_add(popup);
   elm_object_text_set(del, "Delete");
   evas_object_data_set(del, "popup", popup);
   evas_object_smart_callback_add(del, "clicked", _eclair_plist_confirm_delete, row);
   elm_object_part_content_set(popup, "button2", del);
   evas_object_show(popup);
}

static void _eclair_plist_row_add(Eclair_Plist_Item *item)
{
   Evas_Object *line, *pick, *del;
   Eclair_Plist_Row *row = calloc(1, sizeof(*row));
   if (!row) return;
   row->item = item;

   line = _eclair_dialogs_box(_load_list, EINA_TRUE);
   elm_box_homogeneous_set(line, EINA_FALSE);
   evas_object_size_hint_weight_set(line, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(line, EVAS_HINT_FILL, 0.0);
   row->line = line;
   evas_object_event_callback_add(line, EVAS_CALLBACK_DEL, _eclair_plist_row_deleted, row);

   pick = elm_button_add(line);
   elm_object_text_set(pick, item->label);
   evas_object_size_hint_weight_set(pick, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(pick, EVAS_HINT_FILL, 0.5);
   evas_object_size_hint_min_set(pick, 0, eclair_scale_pixels(40));
   evas_object_smart_callback_add(pick, "clicked", _eclair_plist_pick, row);
   elm_box_pack_end(line, pick);
   evas_object_show(pick);

   if (!_load_adding) {
      del = elm_button_add(line);
      /* TRASH-ICON: trash-can icon (Clarity style); other themes keep the text */
      if (!elm_object_style_set(del, "eclair_trash"))
         elm_object_text_set(del, "Delete");
      elm_object_tooltip_text_set(del, "Delete playlist");
      evas_object_size_hint_weight_set(del, 0.0, 0.0);
      evas_object_size_hint_align_set(del, EVAS_HINT_FILL, 0.5);
      evas_object_size_hint_min_set(del, eclair_scale_pixels(56), eclair_scale_pixels(40));
      evas_object_smart_callback_add(del, "clicked", _eclair_plist_delete_clicked, row);
      elm_box_pack_end(line, del);
      evas_object_show(del);
   }

   elm_box_pack_end(_load_list, line);
   evas_object_show(line);
   _load_count++;
}

/* Fill the list with the playlists that match the search box. */
static void _eclair_plist_populate(void)
{
   char *query = NULL, *key = NULL;
   const char *q = "";
   Eina_List *l;
   Eclair_Plist_Item *item;

   if (!_load_list) return;
   if (_load_search) {
      query = elm_entry_markup_to_utf8(elm_entry_entry_get(_load_search));
      key = _eclair_dialogs_fold(query ? query : "");
      if (key) {
         q = key;
         while (*q == ' ') q++;
      }
   }
   elm_box_clear(_load_list);
   _load_count = 0;
   EINA_LIST_FOREACH(_load_items, l, item)
      if (!*q || strstr(item->key, q)) _eclair_plist_row_add(item);
   if (!_load_count) _eclair_plist_add_placeholder(*q != 0);
   free(query);
   free(key);
}

static void _eclair_plist_search_changed(void *data, Evas_Object *obj, void *event)
{
   _eclair_plist_populate();
}

/* ---- "New playlist" from the chooser ---- */
static void _eclair_new_plist_deleted(void *data, Evas *evas, Evas_Object *obj, void *event)
{
   free(data);
}

static void _eclair_new_plist_cancel(void *data, Evas_Object *obj, void *event)
{
   Eclair_New_Plist *np = data;
   evas_object_del(np->popup);
}

static void _eclair_new_plist_ok(void *data, Evas_Object *obj, void *event)
{
   Eclair_New_Plist *np = data;
   char *text = elm_entry_markup_to_utf8(elm_entry_entry_get(np->entry));
   char name[160] = "", path[1400];
   char *dir;
   Eclair_Dialogs_Manager *manager = np->manager;
   size_t n = 0;
   const char *p = text ? text : "";

   while (*p == ' ' || *p == '.') p++;
   for (; *p && n < sizeof(name) - 1; p++) {
      if ((unsigned char)*p < 32) continue;
      name[n++] = (*p == '/' || *p == '\\') ? '-' : *p;
   }
   while (n > 0 && name[n - 1] == ' ') name[--n] = 0;
   free(text);
   if (n > 5 && _eclair_dialogs_is_m3u(name)) {
      *strrchr(name, '.') = 0;
      n = strlen(name);
   }
   if (!n || !_load_tracks || !(dir = _eclair_dialogs_playlist_dir())) {
      if (!n) elm_object_part_text_set(np->popup, "title,text", "Type a name for the playlist");
      return;
   }
   ecore_file_mkpath(dir);
   snprintf(path, sizeof(path), "%s/%s.m3u", dir, name);
   free(dir);
   evas_object_del(np->popup); /* frees np */
   _eclair_load_window_close_cb(NULL, NULL, NULL);
   _eclair_dialogs_add_report(manager, path, _load_tracks, name);
}

static void _eclair_new_plist_open(void *data, Evas_Object *obj, void *event)
{
   Eclair_New_Plist *np;
   Evas_Object *button;
   if (!_load_win || !_load_manager || !(np = calloc(1, sizeof(*np)))) return;
   np->manager = _load_manager;
   np->popup = elm_popup_add(_load_win);
   evas_object_event_callback_add(np->popup, EVAS_CALLBACK_DEL, _eclair_new_plist_deleted, np);
   elm_object_part_text_set(np->popup, "title,text", "New playlist");
   np->entry = elm_entry_add(np->popup);
   elm_entry_single_line_set(np->entry, EINA_TRUE);
   elm_entry_scrollable_set(np->entry, EINA_TRUE);
   elm_object_part_text_set(np->entry, "guide", "Playlist name");
   evas_object_size_hint_weight_set(np->entry, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(np->entry, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_smart_callback_add(np->entry, "activated", _eclair_new_plist_ok, np);
   elm_object_content_set(np->popup, np->entry);
   button = elm_button_add(np->popup);
   elm_object_text_set(button, "Create");
   evas_object_smart_callback_add(button, "clicked", _eclair_new_plist_ok, np);
   elm_object_part_content_set(np->popup, "button1", button);
   button = elm_button_add(np->popup);
   elm_object_text_set(button, "Cancel");
   evas_object_smart_callback_add(button, "clicked", _eclair_new_plist_cancel, np);
   elm_object_part_content_set(np->popup, "button2", button);
   evas_object_show(np->popup);
   elm_object_focus_set(np->entry, EINA_TRUE);
}

static void _eclair_plist_free_paths(Eina_List *paths)
{
   char *path;
   EINA_LIST_FREE(paths, path) free(path);
}

/* tracks: paths to add (ownership passes to the window); NULL lists the saved playlists to load. */
static void _eclair_plist_window_open(Eclair_Dialogs_Manager *manager, Eina_List *tracks, const char *title_text, Eina_Bool from_editor)
{
   Evas_Object *win, *scroller, *button, *content, *host = NULL, *box = NULL;
   Eina_Bool adding = tracks != NULL;
   const char *theme;
   if (!manager || !manager->eclair) {
      _eclair_plist_free_paths(tracks);
      return;
   }
   if (_load_win) {
      if (!adding && !_load_adding) {
         elm_win_raise(_load_win);
         return;
      }
      evas_object_del(_load_win); /* another list (or other songs) was open */
   }
   win = _eclair_dialogs_window(manager, adding ? "eclair-playlist-add" : "eclair-playlists",
                                adding ? "Add to playlist" : "Saved playlists");
   if (!win) {
      _eclair_plist_free_paths(tracks);
      return;
   }
   _load_win = win;
   _load_manager = manager;
   _load_count = 0;
   _load_adding = adding;
   _load_tracks = tracks;
   _load_title = title_text ? strdup(title_text) : NULL;
   _load_from_editor = from_editor;
   evas_object_event_callback_add(win, EVAS_CALLBACK_DEL, _eclair_load_window_deleted, NULL);
   {  /* narrower than the other dialogs, still centered over the main window */
      Evas_Object *parent = manager->eclair->gui_window ? manager->eclair->gui_window->window : NULL;
      int dw = eclair_scale_pixels(480), dh = eclair_scale_pixels(540);
      int px = 0, py = 0, pw = 0, ph = 0;
      evas_object_resize(win, dw, dh);
      if (parent) {
         elm_win_screen_position_get(parent, &px, &py);
         evas_object_geometry_get(parent, NULL, NULL, &pw, &ph);
         if (pw > 0 && ph > 0) {
            int nx = px + (pw - dw) / 2, ny = py + (ph - dh) / 2;
            evas_object_move(win, nx < 0 ? 0 : nx, ny < 0 ? 0 : ny);
         }
      }
   }
   theme = manager->eclair->gui_theme_file;
   eclair_ui_theme_apply(win, theme);

   content = elm_box_add(win);
   elm_box_padding_set(content, 0, eclair_scale_pixels(6));
   evas_object_size_hint_weight_set(content, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(content, EVAS_HINT_FILL, EVAS_HINT_FILL);

   if (adding) {
      char *markup, text[1200];
      const char *shown = _load_title ? _load_title : "these songs";
      Evas_Object *label = elm_label_add(content);
      markup = elm_entry_utf8_to_markup(shown);
      snprintf(text, sizeof(text), "Add <b>%s</b> to:", markup ? markup : "");
      elm_object_text_set(label, text);
      elm_label_ellipsis_set(label, EINA_TRUE);
      evas_object_size_hint_weight_set(label, EVAS_HINT_EXPAND, 0.0);
      evas_object_size_hint_align_set(label, 0.0, 0.5);
      elm_box_pack_end(content, label);
      evas_object_show(label);
      free(markup);
      button = elm_button_add(content);
      elm_object_style_set(button, "eclair_action"); /* EDITOR-ADD: visible outlined button (Clarity) */
      elm_object_text_set(button, "New playlist...");
      evas_object_size_hint_weight_set(button, EVAS_HINT_EXPAND, 0.0);
      evas_object_size_hint_align_set(button, EVAS_HINT_FILL, 0.0);
      evas_object_size_hint_min_set(button, 0, eclair_scale_pixels(36));
      evas_object_smart_callback_add(button, "clicked", _eclair_new_plist_open, NULL);
      elm_box_pack_end(content, button);
      evas_object_show(button);
   }

   _load_search = elm_entry_add(content);
   elm_entry_single_line_set(_load_search, EINA_TRUE);
   elm_entry_scrollable_set(_load_search, EINA_TRUE);
   elm_object_part_text_set(_load_search, "guide", "Search playlists");
   evas_object_size_hint_weight_set(_load_search, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(_load_search, EVAS_HINT_FILL, 0.0);
   evas_object_smart_callback_add(_load_search, "changed,user", _eclair_plist_search_changed, NULL);
   elm_box_pack_end(content, _load_search);
   evas_object_show(_load_search);

   scroller = elm_scroller_add(content);
   elm_scroller_policy_set(scroller, ELM_SCROLLER_POLICY_OFF, ELM_SCROLLER_POLICY_AUTO);
   evas_object_size_hint_weight_set(scroller, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(scroller, EVAS_HINT_FILL, EVAS_HINT_FILL);
   _load_list = elm_box_add(scroller);
   elm_box_padding_set(_load_list, 0, eclair_scale_pixels(6));
   evas_object_size_hint_weight_set(_load_list, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(_load_list, EVAS_HINT_FILL, 0.0);
   elm_object_content_set(scroller, _load_list);
   evas_object_show(_load_list);
   elm_box_pack_end(content, scroller);
   evas_object_show(scroller);
   evas_object_show(content);

   {
      Eclair_Plist_Item *stale;
      EINA_LIST_FREE(_load_items, stale) _eclair_plist_item_free(stale);
   }
   _eclair_plist_items_load();
   _eclair_plist_populate();

   button = elm_button_add(win);
   elm_object_text_set(button, "Close");
   evas_object_size_hint_weight_set(button, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(button, EVAS_HINT_FILL, EVAS_HINT_FILL);
   evas_object_smart_callback_add(button, "clicked", _eclair_load_window_close_cb, NULL);

   if (theme && edje_file_group_exists(theme, "eclair/playlists")) {
      /* theme frame: rounded well like the main playlist, no header */
      host = elm_layout_add(win);
      elm_layout_file_set(host, theme, "eclair/playlists");
      evas_object_size_hint_weight_set(host, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
      elm_win_resize_object_add(win, host);
      elm_object_part_content_set(host, "eclair.list", content);
      elm_object_part_content_set(host, "eclair.close", button);
      evas_object_show(host);
   } else {
      box = _eclair_dialogs_box(win, EINA_FALSE);
      elm_win_resize_object_add(win, box);
      elm_box_pack_end(box, content);
      evas_object_size_hint_weight_set(button, EVAS_HINT_EXPAND, 0.0);
      elm_box_pack_end(box, button);
      evas_object_show(box);
   }
   evas_object_show(button);
   evas_object_show(win);
   elm_object_focus_set(_load_search, EINA_TRUE);
}

void eclair_dialogs_load_menu(Eclair_Dialogs_Manager *manager, int x, int y)
{
   _eclair_plist_window_open(manager, NULL, NULL, EINA_FALSE);
}

void eclair_dialogs_add_to_playlist(Eclair_Dialogs_Manager *manager)
{
   Eclair_Media_File *track;
   if (!manager || !manager->eclair) return;
   track = eclair_playlist_current_media_file(&manager->eclair->playlist);
   if (!track || !track->path || !track->path[0]) {
      _eclair_dialogs_notice(manager, "There is no song to add");
      return;
   }
   {
      char *title = eclair_utils_mediafile_to_artist_title_string(track), *path = strdup(track->path);
      const char *base = ecore_file_file_get(track->path);
      if (path)
         _eclair_plist_window_open(manager, eina_list_append(NULL, path),
                                   title ? title : (base ? base : track->path), EINA_FALSE);
      free(title);
   }
}

static void _eclair_dialogs_menu_on_add_song(Eclair_Menu_Item *item, void *data)
{
   Eclair *eclair = data;
   if (eclair) eclair_dialogs_add_to_playlist(&eclair->dialogs_manager);
}

static void _eclair_dialogs_native_remove(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   eclair_playlist_remove_selected_media_files(&manager->eclair->playlist);
   manager->playlist_signature = 0;
   _eclair_dialogs_playlist_refresh(manager);
}
/* PLAYLIST-PANEL: Select All / None only touch the tracks the search filter shows */
static void _eclair_dialogs_select_visible(Eclair_Dialogs_Manager *manager, Eina_Bool state)
{
   Eina_List *l;
   Eclair_Media_File *track;
   char *query = elm_entry_markup_to_utf8(elm_entry_entry_get(manager->playlist_search));
   EINA_LIST_FOREACH(manager->eclair->playlist.playlist, l, track) {
      char *title = eclair_utils_mediafile_to_artist_title_string(track);
      const char *name = title ? title : track->path;
      if (_eclair_dialogs_contains(name, query) || _eclair_dialogs_contains(track->path, query))
         track->selected = state;
      free(title);
   }
   free(query);
}

static void _eclair_dialogs_native_select(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   _eclair_dialogs_select_visible(manager, EINA_TRUE);
   eclair_playlist_container_update(manager->eclair->playlist_container);
   _eclair_dialogs_playlist_refresh(manager);
}
static void _eclair_dialogs_native_clear(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   _eclair_dialogs_select_visible(manager, EINA_FALSE);
   eclair_playlist_container_update(manager->eclair->playlist_container);
   _eclair_dialogs_playlist_refresh(manager);
}
static void __attribute__((unused)) _eclair_dialogs_native_play_selected(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   Eina_List *l;
   Eclair_Media_File *track;
   EINA_LIST_FOREACH(manager->eclair->playlist.playlist, l, track) {
      if (!track->selected) continue;
      eclair_playlist_current_set(&manager->eclair->playlist, track);
      eclair_play_current(manager->eclair);
      return;
   }
}
static void _eclair_dialogs_native_close(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   evas_object_del(manager->playlist_window);
}
static void _eclair_dialogs_native_save_named(void *data, Evas_Object *obj, void *event)
{
   eclair_dialogs_save_popup(data, elm_object_top_widget_get(obj));
}

static void __attribute__((unused)) _eclair_dialogs_native_pause(void *data, Evas_Object *obj, void *event)
{ /* PLAYLIST-OPS: toggle */
   Eclair *eclair = ((Eclair_Dialogs_Manager *)data)->eclair;
   if (eclair->state == ECLAIR_PLAYING) eclair_pause(eclair);
   else eclair_play(eclair);
}
static void __attribute__((unused)) _eclair_dialogs_native_stop(void *data, Evas_Object *obj, void *event) { eclair_stop(((Eclair_Dialogs_Manager *)data)->eclair); }

/* UPDATE-PLAYLIST: overwrite the open saved playlist with everything now in the queue. */
static void _eclair_dialogs_native_update(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   Eclair *eclair = manager->eclair;
   char *active = NULL, label[512] = "", text[1200], *dot;
   const char *base;
   int count = eina_list_count(eclair->playlist.playlist);
   Eina_Bool ok;

   if (!eclair_config_get_prop_string(&eclair->config, "playlist", "active", &active) || !active[0]) {
      free(active);
      _eclair_dialogs_notice_on(manager->playlist_window,
                                "No saved playlist is open: load one from Saved playlists or use Save Playlist");
      return;
   }
   if (!count) {
      free(active);
      _eclair_dialogs_notice_on(manager->playlist_window, "The queue is empty, nothing to save");
      return;
   }
   base = ecore_file_file_get(active);
   snprintf(label, sizeof(label), "%s", base ? base : active);
   if ((dot = strrchr(label, '.'))) *dot = 0;
   ok = eclair_playlist_save(&eclair->playlist, active);
   if (ok) snprintf(text, sizeof(text), "Updated \"%s\" (%d songs)", label, count);
   else snprintf(text, sizeof(text), "Could not update \"%s\"", label);
   free(active);
   _eclair_dialogs_notice_on(manager->playlist_window, text);
}

/* EDITOR-ADD: add the songs ticked in the editor to a saved playlist. */
static void _eclair_dialogs_native_add_selected(void *data, Evas_Object *obj, void *event)
{
   Eclair_Dialogs_Manager *manager = data;
   Eina_List *l, *paths = NULL;
   Eclair_Media_File *track;
   char title[64];
   int count = 0;

   EINA_LIST_FOREACH(manager->eclair->playlist.playlist, l, track) {
      char *path;
      if (!track->selected || !track->path || !track->path[0] || !(path = strdup(track->path))) continue;
      paths = eina_list_append(paths, path);
      count++;
   }
   if (!count) {
      _eclair_dialogs_notice_on(manager->playlist_window, "Select songs in the list first");
      return;
   }
   if (count == 1) snprintf(title, sizeof(title), "1 song");
   else snprintf(title, sizeof(title), "%d songs", count);
   _eclair_plist_window_open(manager, paths, title, EINA_TRUE);
}

void eclair_dialogs_playlist_window(Eclair_Dialogs_Manager *manager)
{
   if (!manager || !manager->eclair) return;
   if (manager->playlist_window) { elm_win_activate(manager->playlist_window); return; }
   Evas_Object *win = _eclair_dialogs_window(manager, "eclair-playlist", "Eclair Playlist Manager");
   if (!win) return;
   /* Keep native decorations: Enlightenment supplies its active theme's
    * compositor shadow (including Flat) around this opaque editor window. */
   elm_win_borderless_set(win, EINA_FALSE);
   elm_win_alpha_set(win, EINA_FALSE);
   const char *theme = manager->eclair->gui_theme_file;
   eclair_ui_theme_apply(win, theme);
   manager->playlist_window = win;
   evas_object_event_callback_add(win, EVAS_CALLBACK_DEL, _eclair_dialogs_playlist_deleted, manager);
   Evas_Object *box = _eclair_dialogs_box(win, EINA_FALSE);
   if (theme && edje_file_group_exists(theme, "eclair/editor")) {
      Evas_Object *frame = elm_layout_add(win);
      elm_layout_file_set(frame, theme, "eclair/editor");
      evas_object_size_hint_weight_set(frame, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
      elm_win_resize_object_add(win, frame);
      elm_object_part_content_set(frame, "eclair.content", box);
      evas_object_show(frame);
   } else elm_win_resize_object_add(win, box);
   Evas_Object *toolbar = _eclair_dialogs_box(box, EINA_TRUE);
   evas_object_name_set(toolbar, "playlist-toolbar");
   evas_object_size_hint_weight_set(toolbar, EVAS_HINT_EXPAND, 0.0);
   elm_box_pack_end(box, toolbar);
   _eclair_dialogs_button(toolbar, "Add Files", _eclair_dialogs_native_add, manager);
   _eclair_dialogs_button(toolbar, "All Music", _eclair_dialogs_native_all_music, manager);
   _eclair_dialogs_button(toolbar, "Save Playlist", _eclair_dialogs_native_save_named, manager);
   _eclair_dialogs_button(toolbar, "Update Playlist", _eclair_dialogs_native_update, manager); /* UPDATE-PLAYLIST */
   /* EDITOR-ADD: Pause / Resume and Stop buttons removed (the player has them) */
   manager->playlist_search = elm_entry_add(win);
   elm_entry_single_line_set(manager->playlist_search, EINA_TRUE);
   elm_object_part_text_set(manager->playlist_search, "guide", "Search playlist titles or paths");
   evas_object_size_hint_weight_set(manager->playlist_search, EVAS_HINT_EXPAND, 0.0);
   evas_object_size_hint_align_set(manager->playlist_search, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_pack_end(box, manager->playlist_search);
   evas_object_smart_callback_add(manager->playlist_search, "changed,user", _eclair_dialogs_query_changed, manager);
   evas_object_show(manager->playlist_search);
   manager->playlist_rows = elm_genlist_add(win);
   elm_genlist_mode_set(manager->playlist_rows, ELM_LIST_SCROLL);
   elm_genlist_select_mode_set(manager->playlist_rows, ELM_OBJECT_SELECT_MODE_NONE);
   elm_scroller_policy_set(manager->playlist_rows, ELM_SCROLLER_POLICY_AUTO, ELM_SCROLLER_POLICY_AUTO);
   evas_object_size_hint_weight_set(manager->playlist_rows, EVAS_HINT_EXPAND, EVAS_HINT_EXPAND);
   evas_object_size_hint_align_set(manager->playlist_rows, EVAS_HINT_FILL, EVAS_HINT_FILL);
   elm_box_pack_end(box, manager->playlist_rows);
   evas_object_show(manager->playlist_rows);
   Evas_Object *actions = _eclair_dialogs_box(box, EINA_TRUE);
   evas_object_name_set(actions, "playlist-actions");
   evas_object_size_hint_weight_set(actions, EVAS_HINT_EXPAND, 0.0);
   elm_box_pack_end(box, actions);
   _eclair_dialogs_button(actions, "Select All", _eclair_dialogs_native_select, manager);
   _eclair_dialogs_button(actions, "Select None", _eclair_dialogs_native_clear, manager);
   _eclair_dialogs_button(actions, "Remove Selected", _eclair_dialogs_native_remove, manager);
   _eclair_dialogs_button(actions, "Add to playlist", _eclair_dialogs_native_add_selected, manager); /* EDITOR-ADD */
   _eclair_dialogs_button(actions, "Close", _eclair_dialogs_native_close, manager);
   manager->playlist_status = elm_label_add(win);
   elm_box_pack_end(box, manager->playlist_status);
   evas_object_show(manager->playlist_status);
   manager->playlist_signature = 0;
   _eclair_dialogs_playlist_refresh(manager);
   manager->playlist_refresh = ecore_timer_add(0.5, _eclair_dialogs_playlist_refresh, manager);
   evas_object_resize(win, eclair_scale_pixels(780), eclair_scale_pixels(520));
   _eclair_dialogs_show_deferred(win, box); /* DEFER-SHOW */
}
