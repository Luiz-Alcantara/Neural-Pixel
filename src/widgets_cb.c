#include <glib/gstdio.h>
#include "widgets_cb.h"
#include "constants.h"
#include "file_utils.h"
#include "generate_cb.h"
#include "handle_cache.h"
#include "png_utils.h"
#include "preview_gallery.h"
#include "preview_trash.h"
#include "str_utils.h"
#include "thumbnails.h"
#include "toast_notification.h"

static void show_lora_triggers(GtkWidget *main_win, GtkWidget *main_overlay, char *path);

void generation_snapshot_free(GenerationSnapshotData *job)
{
	if (job == NULL) return;

	g_clear_pointer(&job->saved_images, g_ptr_array_unref);
	g_free(job->upscale_tmp_path);
	g_free(job->output_path);
	g_free(job->img2img_file_path);
	g_free(job->detector_negative_prompt);
	g_free(job->detector_positive_prompt);
	g_free(job->negative_adapters);
	g_free(job->positive_adapters);
	g_free(job->positive_prompt);
	g_free(job->negative_prompt);
	g_free(job->checkpoint_filename);
	g_free(job->detector_filename);
	g_free(job->vae_filename);
	g_free(job->cnet_filename);
	g_free(job->upscaler_filename);
	g_free(job->clip_l_filename);
	g_free(job->clip_g_filename);
	g_free(job->text_enc_filename);
	g_free(job->llm_vision_filename);
	g_free(job->tokenizer_filename);
	g_free(job);
}

void add_image_to_favorites(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	PreviewImageData *data = user_data;
	if (data == NULL || data->image_files == NULL || data->current_image_index == NULL) return;

	guint img_count = data->image_files->len;
	if (img_count == 0) {
		g_printerr("Failed to add image to favorites, no image to add.\n");
		return;
	}

	gint idx = *data->current_image_index;
	if (idx < 0 || (guint)idx >= img_count) {
		g_printerr("Failed to add image to favorites, invalid image index.\n");
		return;
	}

	const gchar *file_to_favorite = g_ptr_array_index(data->image_files, (guint)idx);
	if (file_to_favorite == NULL || check_file_exists(file_to_favorite, 0) != 1) {
		g_printerr("Failed to add image to favorites, the file does not exist.\n");
		return;
	}

	if (check_file_has_line(FAVORITES_PATH, file_to_favorite)) {
		show_toast_notification(GTK_OVERLAY(data->main_overlay), "Already in favorites.", TRUE, TRUE);
		g_printerr("Failed to add image to favorites, it is already favorited.\n");
		return;
	}

	FILE *fcf = g_fopen(FAVORITES_PATH, "ab");
	if (fcf != NULL) {
		int write_res = fprintf(fcf, "%s\n", file_to_favorite);
		int close_res = fclose(fcf);
		if (write_res >= 0 && close_res == 0) {
			show_toast_notification(GTK_OVERLAY(data->main_overlay), "Added to favorites!", TRUE, TRUE);
		} else {
			g_printerr("Failed to write to '%s'.\n", FAVORITES_PATH);
		}
	} else {
		g_printerr("File '%s' does not exist or cannot be accessed.\n", FAVORITES_PATH);
	}
}

static void app_start_data_free(gpointer user_data)
{
	if (user_data == NULL) return;
	AppStartData *data = user_data;
	if (data->is_shutting_down) return;

	g_mutex_lock(&data->progress_mutex);
	data->is_shutting_down = TRUE;
	data->generation_label = NULL;
	if (data->progress_idle_id != 0) {
		g_source_remove(data->progress_idle_id);
		data->progress_idle_id = 0;
	}
	if (data->finish_idle_id != 0) {
		g_source_remove(data->finish_idle_id);
		data->finish_idle_id = 0;
	}
	g_clear_pointer(&data->pending_progress_text, g_free);
	g_mutex_unlock(&data->progress_mutex);

	if (data->job_queue != NULL) {
		g_queue_free_full(data->job_queue, (GDestroyNotify)generation_snapshot_free);
		data->job_queue = NULL;
	}

	if (data->dgl_ctx != NULL) {
		sd_dgl_ctx_cancel(data->dgl_ctx);
	}

	if (data->worker_thread != NULL) {
		gpointer task = g_thread_join(data->worker_thread);
		data->worker_thread = NULL;
		dgl_run_task_free(task);
	}

	if (data->active_job != NULL) {
		generation_snapshot_free(data->active_job);
		data->active_job = NULL;
	}

	sd_set_log_callback(NULL, NULL, false);

	if (data->dgl_ctx != NULL) {
		sd_dgl_ctx_free(data->dgl_ctx);
		data->dgl_ctx = NULL;
	}

	g_clear_pointer(&data->loaded_model_key, g_free);
	g_mutex_clear(&data->progress_mutex);

	GString **gstrings[] = {
		&data->checkpoint_string,
		&data->detector_string,
		&data->vae_string,
		&data->cnet_string,
		&data->upscaler_string,
		&data->clip_l_string,
		&data->clip_g_string,
		&data->text_enc_string,
		&data->llm_vision_string,
		&data->tokenizer_string,
		&data->img2img_file_path,
		&data->preview_label_string
	};

	for (gsize i = 0; i < G_N_ELEMENTS(gstrings); i++) {
		if (*gstrings[i] != NULL) {
			g_string_free(*gstrings[i], TRUE);
			*gstrings[i] = NULL;
		}
	}

	if (data->preview_image_files != NULL) {
		g_ptr_array_free(data->preview_image_files, TRUE);
		data->preview_image_files = NULL;
	}
}

void clear_adapter_cards(GtkWidget *box)
{
	if (box == NULL) return;
	GtkWidget *child = gtk_widget_get_first_child(box);

	while (child != NULL) {
		GtkWidget *next = gtk_widget_get_next_sibling(child);
		gtk_box_remove(GTK_BOX(box), child);
		child = next;
	}
}

void clear_img2img_overlay(GtkOverlay *overlay)
{
	if (overlay == NULL) return;
	GtkWidget *base_child = gtk_overlay_get_child(overlay);
	GtkWidget *child = gtk_widget_get_first_child(GTK_WIDGET(overlay));

	while (child != NULL) {
		GtkWidget *next = gtk_widget_get_next_sibling(child);
		if (child != base_child) gtk_overlay_remove_overlay(overlay, child);
		child = next;
	}
}

static void reset_mask_state(LoadImg2ImgData *data)
{
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->inpaint_check), FALSE);
	clear_img2img_overlay(GTK_OVERLAY(data->overlay_img2img));
}

void clear_mask_btn_cb(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	LoadImg2ImgData *data = user_data;
	if (data == NULL) return;

	reset_mask_state(data);
	show_toast_notification(GTK_OVERLAY(data->main_overlay), "Mask image cleared.", FALSE, FALSE);
}

void clear_img2img_btn_cb(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	LoadImg2ImgData *data = user_data;
	if (data == NULL) return;

	gtk_widget_remove_css_class(data->img2img_visibility_toggle_btn, "custom_btn_img2img");
	if (data->img2img_file_path != NULL) {
		g_string_assign(data->img2img_file_path, OPTIONAL_ITEMS);
	}
	gtk_picture_set_filename(GTK_PICTURE(data->image_wgt), EMPTY_IMG_PATH);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->detector_check), FALSE);
	reset_mask_state(data);
	show_toast_notification(GTK_OVERLAY(data->main_overlay), "Input image cleared.", FALSE, FALSE);
}

gboolean close_app_callback(GtkWindow *win, gpointer user_data)
{
	//GtkWidget *main_overlay = gtk_window_get_child(GTK_WINDOW(win));
	//if (main_overlay) show_toast_notification(GTK_OVERLAY(main_overlay), "Closing App.", TRUE, TRUE);
	app_start_data_free(user_data);
	if (win != NULL) gtk_window_destroy(win);
	return TRUE;
}

void donate_btn_callback(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	(void)user_data;
	GError *error = NULL;

	g_app_info_launch_default_for_uri(DONATE_URL, NULL, &error);

	if (error != NULL) {
		g_printerr("Failed to open donate URL: %s\n", error->message);
		g_error_free(error);
	}
}

void free_preview_data(gpointer data)
{
	PreviewImageData *preview_d = (PreviewImageData *)data;
	if (preview_d == NULL) return;

	if (preview_d->image_widget != NULL) {
		g_object_set_data(G_OBJECT(preview_d->image_widget), "preview-data", NULL);
		g_object_remove_weak_pointer(G_OBJECT(preview_d->image_widget), (gpointer *)&preview_d->image_widget);
		preview_d->image_widget = NULL;
	}

	if (preview_d->metadata_list_box != NULL) {
		g_object_remove_weak_pointer(G_OBJECT(preview_d->metadata_list_box), (gpointer *)&preview_d->metadata_list_box);
		preview_d->metadata_list_box = NULL;
	}

	if (preview_d->gallery_revealer != NULL) {
		g_object_remove_weak_pointer(G_OBJECT(preview_d->gallery_revealer), (gpointer *)&preview_d->gallery_revealer);
		preview_d->gallery_revealer = NULL;
	}

	if (preview_d->load_cancellable != NULL) {
		g_cancellable_cancel(preview_d->load_cancellable);
		g_clear_object(&preview_d->load_cancellable);
	}

	g_clear_object(&preview_d->empty_texture);
	g_clear_object(&preview_d->loading_texture);
	g_free(preview_d);
}

static gboolean steal_scroll_cb(GtkEventControllerScroll *controller, double dx, double dy, gpointer user_data)
{
	(void)controller;
	(void)dx;
	if (user_data == NULL) return FALSE;

	GtkScrolledWindow *properties_scrollable = GTK_SCROLLED_WINDOW(user_data);
	GtkAdjustment *vadjustment = gtk_scrolled_window_get_vadjustment(properties_scrollable);
	if (vadjustment == NULL) return FALSE;

	double current = gtk_adjustment_get_value(vadjustment);
	double step = gtk_adjustment_get_step_increment(vadjustment);
	gtk_adjustment_set_value(vadjustment, current + dy * step);

	return TRUE;
}

static GtkStringList *load_dropdown_model(const char *path, GApplication *app)
{
	GError *err = NULL;
	GtkStringList *new_dd_items = get_files(path, &err);
	if (new_dd_items == NULL) {
		if (err != NULL) {
			g_printerr("Error: %s\n", err->message);
			g_error_free(err);
			if (app != NULL) {
				GtkWindow *win = gtk_application_get_active_window(GTK_APPLICATION(app));
				if (win != NULL) gtk_window_close(win);
			}
		}
		return NULL;
	}
	return new_dd_items;
}

static void dropdown_items_update(const char *path, GtkWidget *dd, GApplication *app)
{
	if (dd == NULL) return;
	GtkStringList *new_dd_items = load_dropdown_model(path, app);
	if (new_dd_items != NULL) {
		gtk_drop_down_set_model(GTK_DROP_DOWN(dd), G_LIST_MODEL(new_dd_items));
		g_object_unref(new_dd_items);
	}
}

void get_backend_info(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	GtkWidget *main_win = (GtkWidget *)user_data;

	size_t needed = sd_list_devices(NULL, 0);
	if (needed == 0) {
		show_simple_message(main_win, "Device Detection Failed", "Failed to detect available compute backends.", 1);
		return;
	}

	char *buf = g_malloc0(needed + 1);
	sd_list_devices(buf, needed + 1);

	GString *msg = g_string_new(NULL);
	char *line = buf;

	while (line != NULL && *line != '\0') {
		char *nl = strchr(line, '\n');
		if (nl != NULL) *nl = '\0';

		char *tab = strchr(line, '\t');
		if (tab != NULL) {
			*tab = '\0';
			char *dev_id = g_strstrip(line);
			char *dev_desc = g_strstrip(tab + 1);
			if (dev_id[0] != '\0') {
				g_string_append_printf(msg, "[ %s ] -> %s\n", dev_id, dev_desc);
			}
		}

		line = (nl != NULL) ? nl + 1 : NULL;
	}

	if (msg->len == 0) {
		show_simple_message(main_win, "Device Detection Failed", "Failed to detect available compute backends.", 1);
	} else {
		show_simple_message(main_win, "Available Backend(s):", msg->str, 0);
	}

	g_string_free(msg, TRUE);
	g_free(buf);
}

guint get_dd_item_count(GtkDropDown *dropdown)
{
	if (dropdown == NULL) return 0;
	GListModel *model = gtk_drop_down_get_model(dropdown);

	if (model == NULL) return 0;
	return g_list_model_get_n_items(model);
}

void kill_stable_diffusion_process(GtkButton *btn, gpointer user_data)
{
	AppStartData *app_data = user_data;
	if (btn != NULL) gtk_widget_set_sensitive(GTK_WIDGET(btn), FALSE);
	if (app_data == NULL) return;

	g_mutex_lock(&app_data->progress_mutex);
	app_data->cancel_requested = TRUE;
	if (app_data->progress_idle_id != 0) {
		g_source_remove(app_data->progress_idle_id);
		app_data->progress_idle_id = 0;
	}
	g_clear_pointer(&app_data->pending_progress_text, g_free);
	GtkWidget *label = app_data->generation_label;
	g_mutex_unlock(&app_data->progress_mutex);

	if (label != NULL) {
		gtk_label_set_text(GTK_LABEL(label), "Cancelling...");
	}

	if (app_data->dgl_ctx != NULL) {
		sd_dgl_ctx_cancel(app_data->dgl_ctx);
	}
}

void kill_cancel_all_btn_cb(GtkButton *btn, gpointer user_data)
{
	if (btn != NULL) gtk_widget_set_sensitive(GTK_WIDGET(btn), FALSE);
	CancelAllData *data = user_data;
	if (data == NULL) return;

	if (data->job_queue != NULL) {
		GenerationSnapshotData *left_jobs;
		while ((left_jobs = g_queue_pop_head(data->job_queue)) != NULL) {
			generation_snapshot_free(left_jobs);
		}
	}
	if (data->queue_size_label != NULL) {
		gtk_widget_set_visible(data->queue_size_label, FALSE);
	}

	kill_stable_diffusion_process(data->halt_btn ? GTK_BUTTON(data->halt_btn) : NULL, data->app_data);
}

void manage_lora_triggers(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	ManageTriggersData *data = user_data;
	if (data == NULL || data->lora_dd == NULL) return;

	GObject *selected_item = gtk_drop_down_get_selected_item(GTK_DROP_DOWN(data->lora_dd));

	if (selected_item == NULL || !GTK_IS_STRING_OBJECT(selected_item)) {
		show_simple_message(data->win, "Error with selected item", "The selected LoRA is not a valid one.", 1);
		return;
	}

	const char *item_string = gtk_string_object_get_string(GTK_STRING_OBJECT(selected_item));

	if (item_string == NULL) {
		show_simple_message(data->win, "Error with selected item", "Failed to get the item string.", 1);
		return;
	}

	const char *last_dot = strrchr(item_string, '.');

	if (last_dot != NULL && last_dot > item_string) {
		gsize len = (gsize)(last_dot - item_string);
		char *fp = g_strdup_printf("%s/%.*s.txt", LORA_TRIGGERS_PATH, (int)len, item_string);
		if (check_file_exists(fp, 1) == 1) {
			show_lora_triggers(data->win, data->main_overlay, fp);
		} else {
			g_printerr("Failed to open or create the file: '%s'\n", fp);
			g_free(fp);
		}
	} else {
		show_simple_message(data->win, "Error checking file extension", "The selected LoRA does not have a valid extension.", 1);
	}
}

void navigate_10_img_prev(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	navigate_preview((PreviewImageData *)user_data, -10);
}

void navigate_img_prev(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	navigate_preview((PreviewImageData *)user_data, -1);
}

void navigate_img_next(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	navigate_preview((PreviewImageData *)user_data, 1);
}

void navigate_10_img_next(GtkButton *btn, gpointer user_data)
{
	(void)btn;
	navigate_preview((PreviewImageData *)user_data, 10);
}

void on_boxr_img_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	PreviewBoxScrollData *data = user_data;
	if (data == NULL) return;

	if (data->debounce_id != 0) {
		g_source_remove(data->debounce_id);
		data->debounce_id = 0;
	}

	g_free(data);
}

void on_boxr_img_hover_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	PreviewBoxHoverData *data = user_data;
	if (data == NULL) return;

	if (data->preview_info_revealer != NULL) {
		g_object_remove_weak_pointer(G_OBJECT(data->preview_info_revealer), (gpointer *)&data->preview_info_revealer);
		data->preview_info_revealer = NULL;
	}

	if (data->preview_gallery_revealer != NULL) {
		g_object_remove_weak_pointer(G_OBJECT(data->preview_gallery_revealer), (gpointer *)&data->preview_gallery_revealer);
		data->preview_gallery_revealer = NULL;
	}

	g_free(data);
}

void on_cancel_all_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

void on_clear_img2img_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	LoadImg2ImgData *data = user_data;
	if (data == NULL) return;

	if (data->cancellable) {
		g_cancellable_cancel(data->cancellable);
		g_clear_object(&data->cancellable);
	}

	g_free(data);
}

void on_generate_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

void on_hide_img_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	free_preview_data(user_data);
}

void on_load_from_img_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	LoadPNGData *data = user_data;
	if (data == NULL) return;

	if (data->cancellable) {
		g_cancellable_cancel(data->cancellable);
		g_clear_object(&data->cancellable);
	}

	g_free(data);
}

void on_lora_triggers_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

static gboolean on_preview_box_scroll_timeout(gpointer user_data)
{
	PreviewBoxScrollData *data = user_data;
	if (data == NULL) return G_SOURCE_REMOVE;

	if (data->scroll_steps != 0) {
		navigate_preview(data->preview_d, data->scroll_steps);
	}

	data->scroll_steps = 0;
	data->debounce_id = 0;
	return G_SOURCE_REMOVE;
}

gboolean on_preview_box_scroll(GtkEventControllerScroll *controller, gdouble dx, gdouble dy, gpointer user_data)
{
	(void)controller;
	(void)dx;
	PreviewBoxScrollData *data = user_data;
	if (data == NULL) return FALSE;

	data->scroll_steps += (dy > 0) - (dy < 0);

	if (data->debounce_id != 0) g_source_remove(data->debounce_id);
	data->debounce_id = g_timeout_add(200, on_preview_box_scroll_timeout, data);

	return TRUE;
}

void on_preview_img_clicked(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data)
{
	(void)n_press;
	if (gesture == NULL || user_data == NULL) return;

	PreviewBoxHoverData *data = user_data;
	GtkWidget *overlay = gtk_event_controller_get_widget(GTK_EVENT_CONTROLLER(gesture));
	if (overlay == NULL) return;

	GtkWidget *picked = gtk_widget_pick(overlay, x, y, GTK_PICK_DEFAULT);

	if (data->preview_info_revealer != NULL &&
	gtk_revealer_get_reveal_child(GTK_REVEALER(data->preview_info_revealer))) {
		GtkWidget *btn = g_object_get_data(G_OBJECT(data->preview_info_revealer), "toggle-btn");
		if (picked == NULL ||
		(picked != data->preview_info_revealer &&
		!gtk_widget_is_ancestor(picked, data->preview_info_revealer) &&
		(btn == NULL || (picked != btn && !gtk_widget_is_ancestor(picked, btn))))) {
			set_preview_info_panel_revealed(data->preview_info_revealer, FALSE);
		}
	}

	if (data->preview_gallery_revealer != NULL &&
	gtk_revealer_get_reveal_child(GTK_REVEALER(data->preview_gallery_revealer))) {
		GtkWidget *info_btn = data->preview_info_revealer ?
			g_object_get_data(G_OBJECT(data->preview_info_revealer), "toggle-btn") : NULL;
		if (picked == NULL ||
		(picked != data->preview_gallery_revealer &&
		!gtk_widget_is_ancestor(picked, data->preview_gallery_revealer) &&
		(info_btn == NULL || (picked != info_btn && !gtk_widget_is_ancestor(picked, info_btn))))) {
			set_preview_gallery_panel_revealed(data->preview_gallery_revealer, FALSE);
		}
	}
}

gboolean on_main_win_key_pressed(GtkEventControllerKey *controller, guint keyv, guint keycode, GdkModifierType state, gpointer user_data)
{
	(void)controller;
	(void)keycode;
	(void)state;
	PreviewBoxHoverData *data = user_data;
	if (data == NULL) return FALSE;

	if (keyv == GDK_KEY_Escape) {
		if (data->preview_info_revealer != NULL &&
		gtk_revealer_get_reveal_child(GTK_REVEALER(data->preview_info_revealer))) {
			set_preview_info_panel_revealed(data->preview_info_revealer, FALSE);
			return TRUE;
		}
		if (data->preview_gallery_revealer != NULL &&
		gtk_revealer_get_reveal_child(GTK_REVEALER(data->preview_gallery_revealer))) {
			set_preview_gallery_panel_revealed(data->preview_gallery_revealer, FALSE);
			return TRUE;
		}
	}

	if (!data->is_hovering_preview) return FALSE;

	switch (keyv) {
		case GDK_KEY_Left:
			navigate_preview(data->preview_d, -1);
			break;
		case GDK_KEY_Right:
			navigate_preview(data->preview_d, 1);
			break;
		default:
			return FALSE;
	}

	return TRUE;
}

void on_preview_widget_enter(GtkEventControllerMotion *controller, double x, double y, gpointer user_data)
{
	(void)controller;
	(void)x;
	(void)y;
	PreviewBoxHoverData *data = user_data;
	if (data == NULL) return;
	data->is_hovering_preview = TRUE;
}

void on_preview_widget_leave(GtkEventControllerMotion *controller, gpointer user_data)
{
	(void)controller;
	PreviewBoxHoverData *data = user_data;
	if (data == NULL) return;
	data->is_hovering_preview = FALSE;
}

void on_reload_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

void on_reset_default_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

static void on_save_triggers_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	SaveTriggersData *data = user_data;
	if (data == NULL) return;
	g_free(data->path);
	g_free(data);
}

void on_set_img2img_from_preview_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

void on_swap_dimensions_btn_destroy(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	g_free(user_data);
}

void quit_btn_callback(GtkWidget *wgt, GtkWidget *win)
{
	(void)wgt;
	if (win != NULL) gtk_window_close(GTK_WINDOW(win));
}

void reload_dropdown(GtkWidget *wgt, gpointer user_data)
{
	(void)wgt;
	ReloadDropDownData *data = user_data;
	if (data == NULL) return;

	dropdown_items_update(CHECKPOINTS_PATH, data->checkpoint_dd, data->app);
	dropdown_items_update(DETECTOR_PATH, data->detector_dd, data->app);
	dropdown_items_update(VAES_PATH, data->vae_dd, data->app);
	dropdown_items_update(CONTROLNET_PATH, data->cnet_dd, data->app);
	dropdown_items_update(UPSCALES_PATH, data->upscaler_dd, data->app);

	GtkStringList *clips_model = load_dropdown_model(CLIPS_PATH, data->app);
	if (clips_model != NULL) {
		if (data->clip_l_dd != NULL) gtk_drop_down_set_model(GTK_DROP_DOWN(data->clip_l_dd), G_LIST_MODEL(clips_model));
		if (data->clip_g_dd != NULL) gtk_drop_down_set_model(GTK_DROP_DOWN(data->clip_g_dd), G_LIST_MODEL(clips_model));
		g_object_unref(clips_model);
	}

	dropdown_items_update(TEXT_ENCODERS_PATH, data->text_enc_dd, data->app);
	dropdown_items_update(LLM_VISION_PATH, data->llm_vision_dd, data->app);
	dropdown_items_update(TOKENIZER_PATH, data->tokenizer_dd, data->app);
	dropdown_items_update(LORAS_PATH, data->lora_dd, data->app);
	dropdown_items_update(EMBEDDINGS_PATH, data->embedding_dd, data->app);
}

void reset_default_btn_cb(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	ResetCbData *data = user_data;
	if (data == NULL) return;

	clear_adapter_cards(data->box_model_adapters_cards);

	gtk_text_buffer_set_text(data->detector_pos_tb, DETECTOR_POSITIVE_PROMPT, -1);
	gtk_text_buffer_set_text(data->detector_neg_tb, DETECTOR_NEGATIVE_PROMPT, -1);
	gtk_text_buffer_set_text(data->pos_tb, POSITIVE_PROMPT, -1);
	gtk_text_buffer_set_text(data->neg_tb, NEGATIVE_PROMPT, -1);

	GtkWidget *default_model_dds[] = {
		data->checkpoint_dd,
		data->detector_dd,
		data->vae_dd,
		data->cnet_dd,
		data->upscaler_dd,
		data->clip_l_dd,
		data->clip_g_dd,
		data->text_enc_dd,
		data->llm_vision_dd,
		data->tokenizer_dd,
		data->lora_dd,
		data->embedding_dd,
		data->vae_tiling_dd
	};
	for (gsize i = 0; i < G_N_ELEMENTS(default_model_dds); i++) {
		gtk_drop_down_set_selected(GTK_DROP_DOWN(default_model_dds[i]), (guint)DEFAULT_MODELS);
	}

	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->checkpoint_family_dd), (guint)DEFAULT_CHECKPOINT_FAMILY);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->sampler_dd), (guint)DEFAULT_SAMPLER);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->scheduler_dd), (guint)DEFAULT_SCHEDULER);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->width_dd), (guint)DEFAULT_SIZE);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->height_dd), (guint)DEFAULT_SIZE);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->hires_upscaler_dd), (guint)DISABLED_OPT);

	GtkWidget *backend_dds[] = {
		data->model_runtime_backend_dd,
		data->model_parameter_backend_dd,
		data->te_runtime_backend_dd,
		data->te_parameter_backend_dd,
		data->vae_runtime_backend_dd,
		data->vae_parameter_backend_dd,
		data->cnet_runtime_backend_dd,
		data->cnet_parameter_backend_dd,
		data->upscaler_runtime_backend_dd,
		data->upscaler_parameter_backend_dd,
		data->detector_runtime_backend_dd,
		data->detector_parameter_backend_dd
	};
	for (gsize i = 0; i < G_N_ELEMENTS(backend_dds); i++) {
		gtk_drop_down_set_selected(GTK_DROP_DOWN(backend_dds[i]), (guint)DEFAULT_BACKEND);
	}

	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->cfg_spin), DEFAULT_CFG);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->cnet_strength_spin), DEFAULT_CNET_STRENGTH);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->flow_shift_spin), DEFAULT_FLOW_SHIFT);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->denoise_spin), DEFAULT_DENOISE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->clip_skip_spin), DEFAULT_CLIP_SKIP);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->upscale_passes_spin), DEFAULT_RP_UPSCALE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->detector_confidence_spin), DEFAULT_DETECTOR_CONFIDENCE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->detector_denoise_spin), DEFAULT_DETECTOR_DENOISE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->detector_inpaint_padding_spin), DEFAULT_DETECTOR_INPAINT_PADDING);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->detector_inpaint_size_spin), DEFAULT_DETECTOR_INPAINT_SIZE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->detector_input_size_spin), DEFAULT_DETECTOR_INPUT_SIZE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->detector_mask_blur_spin), DEFAULT_DETECTOR_MASK_BLUR);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->hires_scale_spin), DEFAULT_HIRES_SCALE);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->hires_steps_spin), DEFAULT_HIRES_STEPS);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->hires_denoise_spin), DEFAULT_HIRES_DENOISE_STR);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->steps_spin), DEFAULT_N_STEPS);
	gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->batch_count_spin), DEFAULT_BATCH_COUNT);

	char seed_str[32];
	g_snprintf(seed_str, sizeof(seed_str), "%lld", DEFAULT_SEED);
	gtk_editable_set_text(GTK_EDITABLE(data->seed_entry), seed_str);

	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->kontext_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->detector_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->inpaint_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->llm_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->mmap_check), FALSE);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(data->fa_auto_btn), TRUE);
	gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(data->lora_mode_auto_btn), TRUE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->taesd_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->update_cache_check), TRUE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->apply_lora_to_te_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->chroma_dit_mask_check), TRUE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->qwen_zero_cond_t_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->qwen_2_turbo_sigma_preset_check), FALSE);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(data->verbose_check), FALSE);
}

static void save_lora_triggers(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	SaveTriggersData *data = user_data;
	if (data == NULL || data->path == NULL || data->text_buffer == NULL) return;

	GtkTextIter tsi;
	GtkTextIter tei;
	gtk_text_buffer_get_bounds(data->text_buffer, &tsi, &tei);
	char *tb_cont = gtk_text_buffer_get_text(data->text_buffer, &tsi, &tei, FALSE);

	GError *error = NULL;
	if (g_file_set_contents(data->path, tb_cont, -1, &error)) {
		show_toast_notification(GTK_OVERLAY(data->main_overlay), "LoRA triggers saved.", FALSE, FALSE);
	} else {
		g_printerr("Error saving LoRA triggers data: %s\n", error ? error->message : "Unknown error");
		g_clear_error(&error);
	}
	g_free(tb_cont);
}

void seed_entry_int_filter(GtkEditable *editable, const char *text, int length, int *position, gpointer user_data)
{
	(void)user_data;
	if (editable == NULL || text == NULL || position == NULL) return;

	const char *current_text = gtk_editable_get_text(editable);
	glong cur_len = g_utf8_strlen(current_text, -1);
	glong pos = (*position < 0 || *position > cur_len) ? cur_len : *position;

	g_autofree char *before = g_utf8_substring(current_text, 0, pos);
	g_autofree char *after = g_utf8_substring(current_text, pos, cur_len);
	g_autofree char *insert_str = (length < 0) ? g_strdup(text) : g_strndup(text, (gsize)length);
	g_autofree char *proposed = g_strconcat(before, insert_str, after, NULL);

	if (proposed[0] == '\0' || strcmp(proposed, "-") == 0) {
		return;
	}

	gint64 seed;
	if (g_ascii_isspace(proposed[0]) || !g_ascii_string_to_signed(proposed, 10, -1, G_MAXINT64, &seed, NULL)) {
		g_signal_stop_emission_by_name(editable, "insert-text");
		g_printerr("Invalid seed input.\n");
	}
}

void send_to_trash_cb(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	if (user_data == NULL) return;
	send_to_trash(user_data);
}

static GtkWidget *create_info_dialog(GtkWidget *parent, const char *title, int width, int height, gboolean modal, GtkWidget **box_out)
{
	GtkWidget *win = gtk_window_new();
	gtk_widget_add_css_class(win, "info_box");
	if (parent != NULL) gtk_window_set_transient_for(GTK_WINDOW(win), GTK_WINDOW(parent));
	gtk_window_set_title(GTK_WINDOW(win), title);
	gtk_window_set_default_size(GTK_WINDOW(win), width, height);
	if (modal) gtk_window_set_modal(GTK_WINDOW(win), TRUE);
	gtk_window_set_resizable(GTK_WINDOW(win), TRUE);
	gtk_window_set_deletable(GTK_WINDOW(win), TRUE);
	gtk_window_set_decorated(GTK_WINDOW(win), TRUE);
	gtk_window_set_destroy_with_parent(GTK_WINDOW(win), TRUE);

	GtkWidget *box = gtk_box_new(GTK_ORIENTATION_VERTICAL, ZERO_SPACING);
	gtk_widget_set_margin_bottom(box, MEDIUM_SPACING);
	gtk_widget_set_margin_end(box, MEDIUM_SPACING);
	gtk_widget_set_margin_start(box, MEDIUM_SPACING);
	gtk_widget_set_margin_top(box, MEDIUM_SPACING);
	gtk_widget_add_css_class(box, "info_box");
	gtk_window_set_child(GTK_WINDOW(win), box);

	*box_out = box;
	return win;
}

static GtkWidget *create_close_button(GtkWidget *win)
{
	GtkWidget *close_btn = gtk_button_new_with_label("Close");
	gtk_widget_add_css_class(close_btn, "custom_btn");
	gtk_widget_set_hexpand(close_btn, TRUE);
	g_signal_connect_swapped(close_btn, "clicked", G_CALLBACK(gtk_window_destroy), win);
	return close_btn;
}

void show_detector_message(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	GtkWidget *info_box = NULL;
	GtkWidget *info_win = create_info_dialog((GtkWidget *)user_data, "About ADetailer", 500, 100, FALSE, &info_box);

	GtkWidget *message_01_lab = gtk_label_new(ADETAILER_DESC_01);
	gtk_widget_add_css_class(message_01_lab, "info_label");
	gtk_label_set_justify(GTK_LABEL(message_01_lab), GTK_JUSTIFY_CENTER);
	gtk_widget_set_margin_top(message_01_lab, LARGE_SPACING);
	gtk_box_append(GTK_BOX(info_box), message_01_lab);

	GtkWidget *adetailer_info_link_btn = gtk_link_button_new_with_label(ADETAILER_INFO_URL, "ADetailer Documentation");
	gtk_widget_set_hexpand(adetailer_info_link_btn, FALSE);
	gtk_widget_set_halign(adetailer_info_link_btn, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(info_box), adetailer_info_link_btn);

	GtkWidget *message_02_lab = gtk_label_new(ADETAILER_DESC_02);
	gtk_widget_add_css_class(message_02_lab, "info_label");
	gtk_label_set_justify(GTK_LABEL(message_02_lab), GTK_JUSTIFY_CENTER);
	gtk_widget_set_margin_top(message_02_lab, LARGE_SPACING);
	gtk_widget_set_margin_bottom(message_02_lab, LARGE_SPACING);
	gtk_box_append(GTK_BOX(info_box), message_02_lab);

	gtk_box_append(GTK_BOX(info_box), create_close_button(info_win));
	gtk_window_present(GTK_WINDOW(info_win));
}

void show_info_message(GtkWidget *wgt, GtkWidget *main_win)
{
	(void)wgt;
	GtkWidget *info_box = NULL;
	GtkWidget *info_win = create_info_dialog(main_win, "About Neural Pixel", 400, 100, FALSE, &info_box);

	GtkWidget *title_lab = gtk_label_new(APP_NAME_VERSION);
	gtk_widget_add_css_class(title_lab, "info_title_label");
	gtk_box_append(GTK_BOX(info_box), title_lab);

	GtkWidget *desc_lab = gtk_label_new(APP_DESC);
	gtk_widget_add_css_class(desc_lab, "info_label");
	gtk_box_append(GTK_BOX(info_box), desc_lab);

	GtkWidget *copyright_lab = gtk_label_new(APP_AUTHOR);
	gtk_widget_add_css_class(copyright_lab, "info_label");
	gtk_box_append(GTK_BOX(info_box), copyright_lab);

	GtkWidget *np_github_link_btn = gtk_link_button_new_with_label(NP_GITHUB, "Neural Pixel source");
	gtk_widget_set_hexpand(np_github_link_btn, FALSE);
	gtk_widget_set_halign(np_github_link_btn, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(info_box), np_github_link_btn);

	GtkWidget *credits_lab = gtk_label_new("Credits:");
	gtk_widget_add_css_class(credits_lab, "info_credits_label");
	gtk_box_append(GTK_BOX(info_box), credits_lab);

	GtkWidget *sdcpp_lab = gtk_label_new(APP_DESC2);
	gtk_widget_add_css_class(sdcpp_lab, "info_label");
	gtk_label_set_justify(GTK_LABEL(sdcpp_lab), GTK_JUSTIFY_CENTER);
	gtk_box_append(GTK_BOX(info_box), sdcpp_lab);

	GtkWidget *sdcpp_github_link_btn = gtk_link_button_new_with_label(SDCPP_GITHUB, "sd.cpp source");
	gtk_widget_set_hexpand(sdcpp_github_link_btn, FALSE);
	gtk_widget_set_halign(sdcpp_github_link_btn, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(info_box), sdcpp_github_link_btn);

	gtk_box_append(GTK_BOX(info_box), create_close_button(info_win));
	gtk_window_present(GTK_WINDOW(info_win));
}

static void show_lora_triggers(GtkWidget *main_win, GtkWidget *main_overlay, char *path)
{
	GtkWidget *triggers_box = NULL;
	GtkWidget *triggers_win = create_info_dialog(main_win, "LoRA Triggers", 800, 500, FALSE, &triggers_box);

	gchar *triggers_text = load_lora_triggers(path);

	GtkWidget *lora_trigger_scr = gtk_scrolled_window_new();
	GtkWidget *lora_trigger_tv = gtk_text_view_new();
	gtk_widget_add_css_class(lora_trigger_tv, "custom_entry");
	GtkTextBuffer *lora_trigger_tb = gtk_text_view_get_buffer(GTK_TEXT_VIEW(lora_trigger_tv));
	gtk_widget_set_hexpand(lora_trigger_tv, TRUE);
	gtk_widget_set_vexpand(lora_trigger_tv, TRUE);
	gtk_text_buffer_set_text(lora_trigger_tb, triggers_text, -1);
	gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(lora_trigger_tv), GTK_WRAP_WORD_CHAR);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(lora_trigger_scr), lora_trigger_tv);
	gtk_box_append(GTK_BOX(triggers_box), lora_trigger_scr);
	g_free(triggers_text);

	GtkWidget *buttons_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous(GTK_BOX(buttons_box), TRUE);
	gtk_box_append(GTK_BOX(triggers_box), buttons_box);

	gtk_box_append(GTK_BOX(buttons_box), create_close_button(triggers_win));

	GtkWidget *save_btn = gtk_button_new_with_label("Save");
	gtk_widget_add_css_class(save_btn, "custom_btn");
	gtk_widget_set_hexpand(save_btn, TRUE);
	gtk_box_append(GTK_BOX(buttons_box), save_btn);

	SaveTriggersData *save_triggers_d = g_new0(SaveTriggersData, 1);
	save_triggers_d->path = path;
	save_triggers_d->text_buffer = lora_trigger_tb;
	save_triggers_d->main_overlay = main_overlay;
	g_signal_connect(save_btn, "clicked", G_CALLBACK(save_lora_triggers), save_triggers_d);
	g_signal_connect(save_btn, "destroy", G_CALLBACK(on_save_triggers_btn_destroy), save_triggers_d);

	gtk_window_present(GTK_WINDOW(triggers_win));
}

void show_no_models_message(GtkWidget *main_win)
{
	GtkWidget *info_box = NULL;
	GtkWidget *info_win = create_info_dialog(main_win, "No Models Found", 500, 100, FALSE, &info_box);

	GtkWidget *message_01_lab = gtk_label_new(APP_MSG_01);
	gtk_widget_add_css_class(message_01_lab, "info_label");
	gtk_label_set_justify(GTK_LABEL(message_01_lab), GTK_JUSTIFY_CENTER);
	gtk_widget_set_margin_top(message_01_lab, LARGE_SPACING);
	gtk_box_append(GTK_BOX(info_box), message_01_lab);

	GtkWidget *links_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous(GTK_BOX(links_box), TRUE);
	gtk_box_append(GTK_BOX(info_box), links_box);

	GtkWidget *civarchive_link_btn = gtk_link_button_new_with_label(CIVARCHIVE_URL, "CivArchive");
	gtk_widget_set_hexpand(civarchive_link_btn, FALSE);
	gtk_widget_set_halign(civarchive_link_btn, GTK_ALIGN_END);
	gtk_box_append(GTK_BOX(links_box), civarchive_link_btn);

	GtkWidget *civitai_link_btn = gtk_link_button_new_with_label(CIVITAI_URL, "CivitAI");
	gtk_widget_set_hexpand(civitai_link_btn, FALSE);
	gtk_widget_set_halign(civitai_link_btn, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(links_box), civitai_link_btn);

	GtkWidget *huggingface_link_btn = gtk_link_button_new_with_label(HUGGINGFACE_URL, "Hugging Face");
	gtk_widget_set_hexpand(huggingface_link_btn, FALSE);
	gtk_widget_set_halign(huggingface_link_btn, GTK_ALIGN_START);
	gtk_box_append(GTK_BOX(links_box), huggingface_link_btn);

	GtkWidget *message_02_lab = gtk_label_new(APP_MSG_02);
	gtk_widget_add_css_class(message_02_lab, "info_label");
	gtk_label_set_justify(GTK_LABEL(message_02_lab), GTK_JUSTIFY_CENTER);
	gtk_widget_set_margin_top(message_02_lab, LARGE_SPACING);
	gtk_widget_set_margin_bottom(message_02_lab, LARGE_SPACING);
	gtk_box_append(GTK_BOX(info_box), message_02_lab);

	gtk_box_append(GTK_BOX(info_box), create_close_button(info_win));
	gtk_window_present(GTK_WINDOW(info_win));
}

void show_simple_message(GtkWidget *win, const char *msg_title_text, const char *msg_text, int is_error)
{
	GtkWidget *message_box = NULL;
	GtkWidget *message_win = create_info_dialog(win, is_error ? "Error" : "Info", 500, 100, TRUE, &message_box);

	GtkWidget *title_label = gtk_label_new(NULL);
	char *markup = g_markup_printf_escaped("<b>%s</b>", msg_title_text ? msg_title_text : "");
	gtk_widget_add_css_class(title_label, "info_label");
	gtk_label_set_markup(GTK_LABEL(title_label), markup);
	g_free(markup);
	gtk_label_set_justify(GTK_LABEL(title_label), GTK_JUSTIFY_CENTER);
	gtk_widget_set_halign(title_label, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(message_box), title_label);

	GtkWidget *body_label = gtk_label_new(msg_text ? msg_text : "");
	gtk_widget_add_css_class(body_label, "info_label");
	gtk_label_set_wrap(GTK_LABEL(body_label), TRUE);
	gtk_label_set_max_width_chars(GTK_LABEL(body_label), 45);
	gtk_label_set_justify(GTK_LABEL(body_label), GTK_JUSTIFY_CENTER);
	gtk_widget_set_halign(body_label, GTK_ALIGN_CENTER);
	gtk_box_append(GTK_BOX(message_box), body_label);

	gtk_box_append(GTK_BOX(message_box), create_close_button(message_win));
	gtk_window_present(GTK_WINDOW(message_win));
}

void stop_spinbutton_scroll(GtkWidget *btn, GtkWidget *properties_scrollable)
{
	if (btn == NULL || properties_scrollable == NULL) return;
	GtkEventController *sc = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
	gtk_event_controller_set_propagation_phase(sc, GTK_PHASE_CAPTURE);
	g_signal_connect(sc, "scroll", G_CALLBACK(steal_scroll_cb), GTK_SCROLLED_WINDOW(properties_scrollable));
	gtk_widget_add_controller(btn, sc);
}

void swap_dimensions_cb(GtkGestureClick *gesture, int n_press, double x, double y, gpointer user_data)
{
	(void)gesture;
	(void)n_press;
	(void)x;
	(void)y;
	SwapDimensionsData *data = user_data;
	if (data == NULL) return;

	guint selected_height = gtk_drop_down_get_selected(GTK_DROP_DOWN(data->height_dd));
	guint selected_width = gtk_drop_down_get_selected(GTK_DROP_DOWN(data->width_dd));
	if (selected_height == GTK_INVALID_LIST_POSITION || selected_width == GTK_INVALID_LIST_POSITION) return;

	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->height_dd), selected_width);
	gtk_drop_down_set_selected(GTK_DROP_DOWN(data->width_dd), selected_height);
}

void random_seed_btn_toggle(GtkWidget *entry_wgt, GtkEntryIconPosition position, gpointer user_data)
{
	(void)user_data;
	if (entry_wgt == NULL) return;

	if (position == GTK_ENTRY_ICON_SECONDARY) {
		char seed_str[32];
		g_snprintf(seed_str, sizeof(seed_str), "%lld", DEFAULT_SEED);
		gtk_editable_set_text(GTK_EDITABLE(entry_wgt), seed_str);
	}
}

void hide_img_btn_cb(GtkButton *btn, gpointer user_data)
{
	if (user_data == NULL) return;
	preview_image_visibility_toggle(btn, user_data);
}

void toggle_img2img_mode(GtkWidget *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;
	gboolean pressed_btn_state = gtk_check_button_get_active(GTK_CHECK_BUTTON(btn));
	gboolean alt_btn_state = gtk_check_button_get_active(GTK_CHECK_BUTTON(user_data));

	if (pressed_btn_state && alt_btn_state) {
		gtk_check_button_set_active(GTK_CHECK_BUTTON(user_data), FALSE);
	}
}

void toggle_fa_options(GtkToggleButton *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;
	if (!gtk_toggle_button_get_active(btn)) return;

	int *i = (int *)user_data;
	const char *label = gtk_button_get_label(GTK_BUTTON(btn));

	if (g_strcmp0(label, "Full") == 0) {
		*i = 2;
	} else if (g_strcmp0(label, "Diffusion") == 0) {
		*i = 1;
	} else {
		*i = 0;
	}
}

void toggle_lora_apply_mode(GtkToggleButton *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;
	if (!gtk_toggle_button_get_active(btn)) return;

	int *i = (int *)user_data;
	const char *label = gtk_button_get_label(GTK_BUTTON(btn));

	if (g_strcmp0(label, "Forward") == 0) {
		*i = 2;
	} else if (g_strcmp0(label, "Merge") == 0) {
		*i = 1;
	} else {
		*i = 0;
	}
}

void toggle_sound_btn_cb(GtkButton *btn, gpointer user_data)
{
	AppStartData *app_data = user_data;
	gboolean enabled = !get_toast_sound_enabled();

	set_toast_sound_enabled(enabled);
	if (app_data) app_data->sound_bool = enabled ? ENABLED_OPT : DISABLED_OPT;

	gtk_button_set_icon_name(btn, enabled ? "audio-volume-high-symbolic" : "audio-volume-muted-symbolic");
	update_prefs_cache_bool("sound_bool", enabled);
}

void toggle_verbose_check_cb(GtkCheckButton *btn, gpointer user_data)
{
	AppStartData *app_data = user_data;
	gboolean enabled = gtk_check_button_get_active(btn);

	if (app_data) g_atomic_int_set(&app_data->verbose_bool, enabled ? ENABLED_OPT : DISABLED_OPT);
	update_prefs_cache_bool("verbose_bool", enabled);
}

void toggle_preview_gallery_panel(GtkButton *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;
	GtkWidget *revealer = GTK_WIDGET(user_data);
	gboolean reveal = !gtk_revealer_get_reveal_child(GTK_REVEALER(revealer));
	set_preview_gallery_panel_revealed(revealer, reveal);
}

void toggle_preview_info_panel(GtkButton *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;
	GtkWidget *revealer = GTK_WIDGET(user_data);
	gboolean reveal = !gtk_revealer_get_reveal_child(GTK_REVEALER(revealer));
	set_preview_info_panel_revealed(revealer, reveal);
}

void toggle_wgt_visibility(GtkButton *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;
	GtkWidget *wgt = GTK_WIDGET(user_data);
	gboolean new_visible = !gtk_widget_get_visible(wgt);

	gtk_widget_set_visible(wgt, new_visible);

	GtkImage *icon = g_object_get_data(G_OBJECT(btn), "toggle-icon");
	if (icon != NULL) {
		gtk_image_set_from_icon_name(icon, new_visible ? "pan-down-symbolic" : "pan-end-symbolic");
	}

	int *state_bool = g_object_get_data(G_OBJECT(btn), "state-bool");
	if (state_bool != NULL) *state_bool = new_visible ? ENABLED_OPT : DISABLED_OPT;

	const char *cache_key = g_object_get_data(G_OBJECT(btn), "cache-key");
	if (cache_key != NULL) update_prefs_cache_bool(cache_key, new_visible);
}
