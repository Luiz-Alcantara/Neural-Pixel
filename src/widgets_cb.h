#ifndef WIDGETS_CB_H
#define WIDGETS_CB_H

#include <gtk/gtk.h>
#include "structs.h"

void generation_snapshot_free(GenerationSnapshotData *job);

void show_simple_message(GtkWidget *win, const char *msg_title_text, const char *msg_text, int is_error);

void show_info_message (GtkWidget *wgt, GtkWidget *main_win);

void add_image_to_favorites(GtkWidget *btn, gpointer user_data);

void app_start_data_free(gpointer user_data);

void array_strings_free(const char **list);

void clear_adapter_cards(GtkWidget *box);

void clear_img2img_overlay(GtkOverlay *overlay);

void clear_mask_btn_cb (GtkButton *btn, gpointer user_data);

void clear_img2img_btn_cb (GtkButton *btn, gpointer user_data);

gboolean close_app_callback(GtkWindow *win, gpointer user_data);

void donate_btn_callback(GtkButton *btn, gpointer user_data);

void dropdown_items_update(const char *path, GtkWidget *dd, GApplication *app);

void free_preview_data(gpointer data);

void get_backend_info(GtkButton *btn, gpointer user_data);

guint get_dd_item_count(GtkDropDown *dropdown);

void kill_stable_diffusion_process(GtkButton *btn, gpointer user_data);

void kill_cancel_all_btn_cb(GtkButton *btn, gpointer user_data);

void manage_lora_triggers (GtkButton *btn, gpointer user_data);

void navigate_10_img_prev(GtkButton* btn, gpointer user_data);

void navigate_img_prev(GtkButton* btn, gpointer user_data);

void navigate_img_next(GtkButton* btn, gpointer user_data);

void navigate_10_img_next(GtkButton* btn, gpointer user_data);

void on_boxr_img_destroy (GtkWidget* wgt, gpointer user_data);

void on_boxr_img_hover_destroy (GtkWidget* wgt, gpointer user_data);

void on_cancel_all_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_clear_img2img_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_dd_const_destroy (GtkWidget* wgt, gpointer user_data);

void on_generate_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_hide_img_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_load_from_img_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_lora_triggers_btn_destroy (GtkWidget* wgt, gpointer user_data);

gboolean on_preview_box_scroll (GtkEventControllerScroll *controller, gdouble dx, gdouble dy, gpointer user_data);

gboolean on_main_win_key_pressed (GtkEventControllerKey *controller, guint keyv, guint keycode, GdkModifierType state, gpointer user_data);

gboolean on_preview_widget_enter(GtkEventControllerMotion *controller, double x, double y, gpointer user_data);

gboolean on_preview_widget_leave(GtkEventControllerMotion *controller, gpointer user_data);

void on_reload_btn_destroy(GtkWidget* wgt, gpointer user_data);

void on_reset_default_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_set_img2img_from_preview_btn_destroy (GtkWidget* wgt, gpointer user_data);

void on_swap_dimensions_btn_destroy (GtkWidget *wgt, gpointer user_data);

void quit_btn_callback (GtkWidget *wgt, GtkWidget *win);

void reload_dropdown(GtkWidget* wgt, gpointer user_data);

void reset_default_btn_cb (GtkWidget* btn, gpointer user_data);

void seed_entry_int_filter(GtkEditable *editable, const char *text, int length, int *position, gpointer user_data);

void send_to_trash_cb(GtkWidget* btn, gpointer user_data);

void set_dropdown_selected_item(GtkWidget* wgt, GParamSpec *pspec, gpointer user_data);

void show_detector_message(GtkWidget *btn, gpointer user_data);

void show_no_models_message(GtkWidget *main_win);

void stop_spinbutton_scroll(GtkWidget *btn, GtkWidget *properties_scrollable);

void swap_dimensions_cb(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data);

void random_seed_btn_toggle(GtkWidget *entry_wgt, GtkEntryIconPosition position, GdkEvent *event, gpointer user_data);

void hide_img_btn_cb(GtkButton *btn, gpointer user_data);

void toggle_img2img_mode(GtkWidget *wgt, gpointer user_data);

void toggle_extra_options(GtkCheckButton *btn, gpointer user_data);

void toggle_fa_options(GtkToggleButton *btn, gpointer user_data);

void toggle_sound_btn_cb(GtkButton *btn, gpointer user_data);

void toggle_verbose_check_cb(GtkCheckButton *btn, gpointer user_data);

void toggle_wgt_visibility(GtkButton *btn, gpointer user_data);

#endif // WIDGETS_CB_H
