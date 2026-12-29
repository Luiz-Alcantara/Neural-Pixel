#include <math.h>
#include <stdio.h>
#include <string.h>
#include <glib/gstdio.h>
#include "constants.h"
#include "cmd_generator.h"
#include "file_utils.h"
#include "generate_cb.h"
#include "png_utils.h"
#include "preview_gallery.h"
#include "str_utils.h"
#include "toast_notification.h"
#include "widgets_cb.h"

typedef enum {
	DGL_PHASE_GENERATING = 0,
	DGL_PHASE_HIRES = 1,
	DGL_PHASE_ADETAILER = 2
} DglSamplingPhase;

typedef struct {
	AppStartData *app_data;
	GenerationSnapshotData *snapshot;
	char *script_src;
	gboolean is_upscale_step;
	gboolean is_adetailer_only;
	gboolean has_hires;
	gboolean has_adetailer;
	gboolean unload_before_run;
	gboolean mmap_enabled;
	int n_total_images;
	int n_current_upscale;
	int n_current_image;
	int sample_pass_in_image;
	int last_sample_pass;
	DglSamplingPhase phase;
	sd_status_t status;
	char *error_msg;
} DglRunTask;

static void start_generation(gpointer user_data);
static void finish_generation_job(GenerationSnapshotData *data);
static void on_step_complete(GenerationSnapshotData *data);
static void start_next_upscale(GenerationSnapshotData *data);

static gboolean has_selected_value(const char *value)
{
	return value != NULL && value[0] != '\0' && strcmp(value, OPTIONAL_ITEMS) != 0;
}

static void write_log_line(FILE *stream, const char *text, gboolean flush_stream)
{
	size_t len = strlen(text);
	if (text[len - 1] == '\n') {
		fprintf(stream, "%s", text);
	} else {
		fprintf(stream, "%s\n", text);
	}
	if (flush_stream) fflush(stream);
}

static void on_sd_log(enum sd_log_level_t level, const char *text, void *user_data)
{
	AppStartData *app_data = user_data;
	if (text == NULL || text[0] == '\0') return;
	if (level == SD_LOG_ERROR) {
		write_log_line(stderr, text, FALSE);
		return;
	}
	if (app_data != NULL && g_atomic_int_get(&app_data->verbose_bool) == ENABLED_OPT) {
		if (strstr(text, "unused lora tensor") == NULL) {
			write_log_line(stdout, text, TRUE);
		}
	}
}

void init_sd_logging(AppStartData *app_data)
{
	sd_set_log_callback(on_sd_log, app_data, false);
}

void dgl_run_task_free(gpointer ptr)
{
	DglRunTask *task = ptr;
	if (task == NULL) return;
	g_free(task->script_src);
	g_free(task->error_msg);
	g_free(task);
}

static void get_adapters_strings(GtkWidget *adapter_box, char **pos_out, char **neg_out)
{
	GString *pos = g_string_new("");
	GString *neg = g_string_new("");

	if (adapter_box != NULL) {
		for (GtkWidget *card = gtk_widget_get_first_child(adapter_box); card != NULL; card = gtk_widget_get_next_sibling(card)) {
			const char *name = g_object_get_data(G_OBJECT(card), "adapter-name");
			if (name == NULL) continue;

			int adapter_type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(card), "adapter-type"));

			if (adapter_type == ADAPTER_LORA) {
				GtkSpinButton *spin = g_object_get_data(G_OBJECT(card), "adapter-spin");
				if (spin != NULL) {
					gchar spin_value_buf[G_ASCII_DTOSTR_BUF_SIZE];
					g_ascii_formatd(spin_value_buf, sizeof(spin_value_buf), "%.2f", gtk_spin_button_get_value(spin));
					g_string_append_printf(pos, " <lora:%s:%s>", name, spin_value_buf);
				}
			} else if (adapter_type == ADAPTER_EMBEDDING) {
				GtkButton *toggle_btn = g_object_get_data(G_OBJECT(card), "adapter-prompt-toggle-btn");
				if (toggle_btn != NULL) {
					const char *label = gtk_button_get_label(toggle_btn);
					if (g_strcmp0(label, "PP") == 0) {
						g_string_append_printf(pos, " (embedding:%s)", name);
					} else if (g_strcmp0(label, "NP") == 0) {
						g_string_append_printf(neg, " (embedding:%s)", name);
					}
				}
			}
		}
	}

	*pos_out = g_string_free(pos, FALSE);
	*neg_out = g_string_free(neg, FALSE);
}

static char *get_dd_selected_strdup(GtkDropDown *dd, const char *fallback)
{
	if (dd == NULL) return g_strdup(fallback);
	GObject *sel = gtk_drop_down_get_selected_item(dd);

	if (sel != NULL && GTK_IS_STRING_OBJECT(sel)) {
		const char *str = gtk_string_object_get_string(GTK_STRING_OBJECT(sel));
		if (str != NULL) return g_strdup(str);
	}
	return g_strdup(fallback);
}

static char *get_text_buffer_strdup(GtkTextBuffer *tb)
{
	if (tb == NULL) return g_strdup("");
	GtkTextIter start;
	GtkTextIter end;
	gtk_text_buffer_get_bounds(tb, &start, &end);
	return gtk_text_buffer_get_text(tb, &start, &end, FALSE);
}

static int get_dd_selected_int(GtkDropDown *dd, int fallback)
{
	if (dd == NULL) return fallback;
	guint sel = gtk_drop_down_get_selected(dd);
	if (sel == GTK_INVALID_LIST_POSITION) return fallback;
	return (int)sel;
}

static const char *safe_list_item(const char * const *list, size_t count, int index, int fallback_index)
{
	if (count > 1 && index >= 0 && (size_t)index < count - 1) return list[index];
	if (count > 1 && fallback_index >= 0 && (size_t)fallback_index < count - 1) return list[fallback_index];
	return OPTIONAL_ITEMS;
}

static gboolean is_adetailer_existing_job(const GenerationSnapshotData *data)
{
	if (!data->detector_enabled || !has_selected_value(data->detector_filename) || !has_selected_value(data->img2img_file_path)) {
		return FALSE;
	}
	gboolean cnet_allowed = (data->checkpoint_family_index == MODEL_FAMILY_SD) ||
		(data->checkpoint_family_index == MODEL_FAMILY_Z_IMAGE && has_selected_value(data->vae_filename));

	if (cnet_allowed && has_selected_value(data->cnet_filename)) return FALSE;
	return TRUE;
}

static int count_existing_saved_images(GPtrArray *saved_images)
{
	if (saved_images == NULL) return 0;
	int count = 0;
	for (guint i = 0; i < saved_images->len; i++) {
		const char *path = g_ptr_array_index(saved_images, i);
		if (path != NULL && check_file_exists(path, 0) == 1) count++;
	}
	return count;
}

static gboolean apply_progress_label_idle(gpointer user_data)
{
	AppStartData *app_data = user_data;
	if (app_data == NULL) return G_SOURCE_REMOVE;

	g_mutex_lock(&app_data->progress_mutex);
	char *text = app_data->pending_progress_text;
	app_data->pending_progress_text = NULL;
	app_data->progress_idle_id = 0;
	gboolean skip = app_data->is_shutting_down || app_data->cancel_requested;
	GtkWidget *label = app_data->generation_label;
	g_mutex_unlock(&app_data->progress_mutex);

	if (!skip && text != NULL && label != NULL) gtk_label_set_text(GTK_LABEL(label), text);

	g_free(text);
	return G_SOURCE_REMOVE;
}

static void post_progress_label(AppStartData *app_data, const char *text)
{
	if (app_data == NULL || text == NULL) return;

	g_mutex_lock(&app_data->progress_mutex);
	if (!app_data->is_shutting_down && !app_data->cancel_requested) {
		g_free(app_data->pending_progress_text);
		app_data->pending_progress_text = g_strdup(text);
		if (app_data->progress_idle_id == 0) {
			app_data->progress_idle_id = g_idle_add(apply_progress_label_idle, app_data);
		}
	}
	g_mutex_unlock(&app_data->progress_mutex);
}

static int calc_progress_pct(int64_t completed, int64_t total)
{
	if (total <= 0 || completed <= 0) return 0;
	if (completed >= total) return 100;
	int pct = (int)((double)completed * 100.0 / (double)total + 0.5);
	return pct > 100 ? 100 : pct;
}

static void on_dgl_progress(const sd_generation_progress_t *progress, void *userdata)
{
	DglRunTask *task = userdata;
	if (task == NULL || progress == NULL || task->app_data == NULL) return;

	const char *stage = progress->stage ? progress->stage : "";
	char label[128];

	if (task->is_upscale_step || strstr(stage, "upscal") != NULL) {
		if (progress->total > 0) {
			snprintf(label, sizeof(label), "Upscaling %d%% (%d/%d)",
				calc_progress_pct(progress->completed, progress->total),
				task->n_current_upscale, task->n_total_images);
		} else {
			snprintf(label, sizeof(label), "Upscaling (%d/%d)...",
				task->n_current_upscale, task->n_total_images);
		}
	} else if (strcmp(stage, "loading") == 0) {
		if (progress->total > 0) {
			snprintf(label, sizeof(label), "Loading %d%%...",
				calc_progress_pct(progress->completed, progress->total));
		} else {
			snprintf(label, sizeof(label), "Loading Models...");
		}
	} else if (strcmp(stage, "sampling") == 0) {
		const sd_sampling_progress_t *sp = (const sd_sampling_progress_t *)progress->stage_data;
		if (sp != NULL && sp->sample_pass != task->last_sample_pass) {
			task->last_sample_pass = sp->sample_pass;
			int completed_imgs = (task->snapshot != NULL)
				? count_existing_saved_images(task->snapshot->saved_images)
				: 0;
			if (task->is_adetailer_only) {
				task->n_current_image = completed_imgs + 1;
				if (task->n_current_image > task->n_total_images) task->n_current_image = task->n_total_images;
				task->phase = DGL_PHASE_ADETAILER;
			} else {
				if (completed_imgs >= task->n_current_image) {
					task->sample_pass_in_image = 0;
				}
				task->sample_pass_in_image++;
				if (task->sample_pass_in_image == 1) {
					task->n_current_image = completed_imgs + 1;
					if (task->n_current_image > task->n_total_images) task->n_current_image = task->n_total_images;
					task->phase = DGL_PHASE_GENERATING;
				} else if (task->has_hires && task->sample_pass_in_image == 2) {
					task->phase = DGL_PHASE_HIRES;
				} else if (task->has_adetailer) {
					task->phase = DGL_PHASE_ADETAILER;
				} else {
					task->sample_pass_in_image = 1;
					task->n_current_image = completed_imgs + 1;
					if (task->n_current_image > task->n_total_images) task->n_current_image = task->n_total_images;
					task->phase = DGL_PHASE_GENERATING;
				}
			}
		}

		const char *prefix = "Generating";
		if (task->phase == DGL_PHASE_HIRES) prefix = "Refining";
		else if (task->phase == DGL_PHASE_ADETAILER) prefix = "ADetailer";

		int cur_img = task->n_current_image > 0 ? task->n_current_image : 1;
		int pct = calc_progress_pct(progress->completed, progress->total);

		if (sp != NULL && isfinite(sp->step_seconds) && sp->step_seconds > 0.0f) {
			if (sp->step_seconds < 1.0f) {
				double rate = 1.0 / (double)sp->step_seconds;
				if (isfinite(rate)) {
					snprintf(label, sizeof(label), "%s %d%% (%d/%d) @ %.1fit/s",
						prefix, pct, cur_img, task->n_total_images, rate);
				} else {
					snprintf(label, sizeof(label), "%s %d%% (%d/%d)",
						prefix, pct, cur_img, task->n_total_images);
				}
			} else {
				snprintf(label, sizeof(label), "%s %d%% (%d/%d) @ %.1fs/it",
					prefix, pct, cur_img, task->n_total_images, sp->step_seconds);
			}
		} else {
			snprintf(label, sizeof(label), "%s %d%% (%d/%d)",
				prefix, pct, cur_img, task->n_total_images);
		}
	} else if (strstr(stage, "encode") != NULL) {
		if (progress->total > 0) {
			snprintf(label, sizeof(label), "Encoding %d%%...",
				calc_progress_pct(progress->completed, progress->total));
		} else {
			snprintf(label, sizeof(label), "Encoding...");
		}
	} else if (strstr(stage, "decode") != NULL) {
		int cur_img = task->n_current_image > 0 ? task->n_current_image : 1;
		if (progress->total > 0) {
			snprintf(label, sizeof(label), "Decoding %d%% (%d/%d)",
				calc_progress_pct(progress->completed, progress->total),
				cur_img, task->n_total_images);
		} else {
			snprintf(label, sizeof(label), "Decoding (%d/%d)...",
				cur_img, task->n_total_images);
		}
	} else if (strstr(stage, "detect") != NULL) {
		snprintf(label, sizeof(label), "ADetailer Detecting...");
	} else if (progress->total > 0) {
		snprintf(label, sizeof(label), "Processing %d%%...",
			calc_progress_pct(progress->completed, progress->total));
	} else {
		snprintf(label, sizeof(label), "Processing...");
	}

	post_progress_label(task->app_data, label);
}

static gboolean on_dgl_run_finished_idle(gpointer user_data)
{
	DglRunTask *task = user_data;
	if (task == NULL) return G_SOURCE_REMOVE;

	AppStartData *app_data = task->app_data;

	g_mutex_lock(&app_data->progress_mutex);
	app_data->finish_idle_id = 0;
	gboolean shutting_down = app_data->is_shutting_down;
	if (app_data->progress_idle_id != 0) {
		g_source_remove(app_data->progress_idle_id);
		app_data->progress_idle_id = 0;
	}
	g_clear_pointer(&app_data->pending_progress_text, g_free);
	g_mutex_unlock(&app_data->progress_mutex);

	if (app_data->worker_thread != NULL) {
		g_thread_join(app_data->worker_thread);
		app_data->worker_thread = NULL;
	}

	if (shutting_down) {
		dgl_run_task_free(task);
		return G_SOURCE_REMOVE;
	}

	GenerationSnapshotData *snapshot = task->snapshot;
	sd_status_t status = task->status;
	char *error_msg = task->error_msg;
	task->error_msg = NULL;
	dgl_run_task_free(task);

	snapshot->process_succeeded = (status == SD_STATUS_OK);

	if (status != SD_STATUS_OK && status != SD_STATUS_CANCELLED) {
		const char *msg = (error_msg != NULL && error_msg[0] != '\0') ? error_msg : "DGL execution failed.";
		show_simple_message(snapshot->win, "DGL Execution Error", msg, 1);
	}
	g_free(error_msg);

	on_step_complete(snapshot);
	return G_SOURCE_REMOVE;
}

static gpointer dgl_worker_thread_fn(gpointer user_data)
{
	DglRunTask *task = user_data;
	AppStartData *app_data = task->app_data;
	sd_dgl_ctx_t *ctx = app_data->dgl_ctx;

	g_mutex_lock(&app_data->progress_mutex);
	gboolean cancelled = app_data->is_shutting_down || app_data->cancel_requested;
	g_mutex_unlock(&app_data->progress_mutex);

	if (cancelled) {
		task->status = SD_STATUS_CANCELLED;
	} else {
		if (task->unload_before_run) {
			sd_dgl_ctx_unload_models(ctx);
		}

		g_mutex_lock(&app_data->progress_mutex);
		cancelled = app_data->is_shutting_down || app_data->cancel_requested;
		g_mutex_unlock(&app_data->progress_mutex);

		if (cancelled) {
			task->status = SD_STATUS_CANCELLED;
		} else {
			sd_dgl_ctx_set(ctx, "enable_mmap", task->mmap_enabled ? "true" : "false");

			sd_progress_options_t opts;
			memset(&opts, 0, sizeof(opts));
			opts.console_progress = false;
			sd_dgl_ctx_set_progress_callback(ctx, on_dgl_progress, task, &opts);

			sd_dgl_result_t *result = NULL;
			task->status = sd_dgl_run(ctx, task->script_src, NULL, 0, &result);
			if (task->status != SD_STATUS_OK && task->status != SD_STATUS_CANCELLED) {
				const char *err = sd_dgl_error();
				if (err != NULL && err[0] != '\0') {
					task->error_msg = g_strdup(err);
				}
			}
			if (result != NULL) {
				sd_dgl_result_free(result);
			}

			sd_dgl_ctx_set_progress_callback(ctx, NULL, NULL, NULL);
		}
	}

	g_mutex_lock(&app_data->progress_mutex);
	if (!app_data->is_shutting_down) {
		app_data->finish_idle_id = g_idle_add(on_dgl_run_finished_idle, task);
	}
	g_mutex_unlock(&app_data->progress_mutex);

	return task;
}

static gboolean launch_dgl_worker(GenerationSnapshotData *data, char *script_src, gboolean is_upscale_step, gboolean unload_before_run)
{
	AppStartData *app_data = data->app_data;

	if (app_data->dgl_ctx == NULL) {
		app_data->dgl_ctx = sd_dgl_ctx_create();
		if (app_data->dgl_ctx == NULL) {
			g_free(script_src);
			show_simple_message(data->win, "DGL Initialization Error",
				"Failed to create stable-diffusion DGL context.", 1);
			return FALSE;
		}
	}

	gboolean adetailer_only = !is_upscale_step && is_adetailer_existing_job(data);
	gboolean has_adetailer = !is_upscale_step && data->detector_enabled && has_selected_value(data->detector_filename);
	gboolean has_hires = !is_upscale_step && !adetailer_only &&
		data->hires_upscaler_index > 0 &&
		(size_t)data->hires_upscaler_index < LIST_HIRES_UPSCALERS_COUNT - 1;

	DglRunTask *task = g_new0(DglRunTask, 1);
	task->app_data = app_data;
	task->snapshot = data;
	task->script_src = script_src;
	task->is_upscale_step = is_upscale_step;
	task->is_adetailer_only = adetailer_only;
	task->has_hires = has_hires;
	task->has_adetailer = has_adetailer;
	task->unload_before_run = unload_before_run;
	task->mmap_enabled = data->mmap_enabled;
	task->n_total_images = is_upscale_step
		? (data->saved_images != NULL ? (int)data->saved_images->len : 1)
		: (data->batch_count_value > 0 ? data->batch_count_value : DEFAULT_BATCH_COUNT);
	task->n_current_upscale = is_upscale_step ? (int)data->upscale_index + 1 : 0;
	task->last_sample_pass = 0;

	g_mutex_lock(&app_data->progress_mutex);
	app_data->cancel_requested = FALSE;
	g_mutex_unlock(&app_data->progress_mutex);

	data->process_succeeded = FALSE;
	app_data->active_job = data;
	GError *thread_err = NULL;
	app_data->worker_thread = g_thread_try_new("sd-dgl-worker", dgl_worker_thread_fn, task, &thread_err);
	if (app_data->worker_thread == NULL) {
		app_data->active_job = NULL;
		dgl_run_task_free(task);
		const char *err_msg = (thread_err != NULL && thread_err->message != NULL)
			? thread_err->message
			: "Failed to start generation worker thread.";
		show_simple_message(data->win, "Thread Error", err_msg, 1);
		g_clear_error(&thread_err);
		return FALSE;
	}

	return TRUE;
}

static void replace_output_metadata(const char *result_img_path, const GenerationSnapshotData *data, gint64 seed)
{
	PNGMDData *md = png_metadata_new();

	const char *pos_prompt = data->positive_prompt ? data->positive_prompt : "";
	const char *pos_adapters = data->positive_adapters ? data->positive_adapters : "";
	const char *neg_prompt = data->negative_prompt ? data->negative_prompt : "";
	const char *neg_adapters = data->negative_adapters ? data->negative_adapters : "";

	char *pp = g_strconcat(pos_prompt, pos_adapters, NULL);
	char *np = g_strconcat(neg_prompt, neg_adapters, NULL);

	png_metadata_add(md, "NP-Pos-Prompt",		pp);
	png_metadata_add(md, "NP-Neg-Prompt",		np);
	png_metadata_add(md, "NP-Checkpoint",		g_strdup(data->checkpoint_filename ? data->checkpoint_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-Clip-l",		g_strdup(data->clip_l_filename ? data->clip_l_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-Clip-g",		g_strdup(data->clip_g_filename ? data->clip_g_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-CNet",			g_strdup(data->cnet_filename ? data->cnet_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-LLM-Vision",		g_strdup(data->llm_vision_filename ? data->llm_vision_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-Text-Enc",		g_strdup(data->text_enc_filename ? data->text_enc_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-Tokenizer",		g_strdup(data->tokenizer_filename ? data->tokenizer_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-Upscaler",		g_strdup(data->upscaler_filename ? data->upscaler_filename : OPTIONAL_ITEMS));
	png_metadata_add(md, "NP-VAE",			g_strdup(data->vae_filename ? data->vae_filename : OPTIONAL_ITEMS));

	png_metadata_add(md, "NP-CFG-Scale",		ascii_format_double("%.1f", data->cfg_scale_value));
	png_metadata_add(md, "NP-CNet-Str",		ascii_format_double("%.2f", data->cnet_strength_value));
	png_metadata_add(md, "NP-Denoise-Str",		ascii_format_double("%.2f", data->denoise_strength_value));
	png_metadata_add(md, "NP-Flow-Shift",		ascii_format_double("%.1f", data->flow_shift_value));
	png_metadata_add(md, "NP-Hires-Denoise",	ascii_format_double("%.2f", data->hires_denoise_value));
	png_metadata_add(md, "NP-Hires-Scale",		ascii_format_double("%.2f", data->hires_scale_value));

	png_metadata_add(md, "NP-Model-Family",		g_strdup(safe_list_item(LIST_MODEL_FAMILIES, LIST_MODEL_FAMILIES_COUNT, data->checkpoint_family_index, DEFAULT_CHECKPOINT_FAMILY)));
	png_metadata_add(md, "NP-Batch-Count",		g_strdup_printf("%d", data->batch_count_value));
	png_metadata_add(md, "NP-Clip-Skip",		g_strdup_printf("%d", data->clip_skip_value));
	png_metadata_add(md, "NP-Height",		g_strdup(safe_list_item(LIST_RESOLUTIONS_STR, LIST_RESOLUTIONS_STR_COUNT, data->height_index, DEFAULT_SIZE)));
	png_metadata_add(md, "NP-Hires-Steps",		g_strdup_printf("%d", data->hires_steps_value));
	png_metadata_add(md, "NP-Hires-Upscaler",	g_strdup(safe_list_item(LIST_HIRES_UPSCALERS, LIST_HIRES_UPSCALERS_COUNT, data->hires_upscaler_index, DISABLED_OPT)));
	png_metadata_add(md, "NP-Sampler",		g_strdup(safe_list_item(LIST_SAMPLES, LIST_SAMPLES_COUNT, data->sampler_index, DEFAULT_SAMPLER)));
	png_metadata_add(md, "NP-Scheduler",		g_strdup(safe_list_item(LIST_SCHEDULES, LIST_SCHEDULES_COUNT, data->scheduler_index, DEFAULT_SCHEDULER)));
	png_metadata_add(md, "NP-Steps",		g_strdup_printf("%d", data->step_count_value));
	png_metadata_add(md, "NP-Seed",			g_strdup_printf("%" G_GINT64_FORMAT, seed));
	png_metadata_add(md, "NP-Width",		g_strdup(safe_list_item(LIST_RESOLUTIONS_STR, LIST_RESOLUTIONS_STR_COUNT, data->width_index, DEFAULT_SIZE)));

	GError *error = NULL;
	if (!png_metadata_save(result_img_path, md, &error)) {
		g_warning("Failed to save PNG metadata: %s", error ? error->message : "Unknown error");
		g_clear_error(&error);
	}
	png_metadata_free(md);
}

static char *finalize_output_images(const GenerationSnapshotData *data)
{
	if (data->saved_images != NULL) {
		const char *last_path = NULL;
		for (guint i = 0; i < data->saved_images->len; i++) {
			const char *path = g_ptr_array_index(data->saved_images, i);
			if (path != NULL && check_file_exists(path, 0) == 1) {
				replace_output_metadata(path, data, safe_seed_offset(data->seed_value, i));
				last_path = path;
			}
		}
		return last_path ? g_strdup(last_path) : NULL;
	}

	if (data->output_path == NULL) return NULL;
	size_t output_path_len = strlen(data->output_path);

	if (data->batch_count_value <= 1) {
		if (check_file_exists(data->output_path, 0) == 1) {
			replace_output_metadata(data->output_path, data, safe_seed_offset(data->seed_value, 0));
		}
		return g_strdup(data->output_path);
	}

	if (output_path_len <= 9) return g_strdup(data->output_path);

	size_t base_len = output_path_len - 9;
	char *base = g_strndup(data->output_path, base_len);
	char *last = NULL;

	for (int i = 0; i < data->batch_count_value; i++) {
		g_free(last);
		last = g_strdup_printf("%s_%02d.png", base, i);
		if (check_file_exists(last, 0) == 1) {
			replace_output_metadata(last, data, safe_seed_offset(data->seed_value, (guint)i));
		}
	}

	g_free(base);
	return last;
}

static void finish_generation_job(GenerationSnapshotData *data)
{
	if (data == NULL) return;

	AppStartData *app_data = data->app_data;
	app_data->active_job = NULL;
	const char *icon_n = data->preview_image_toggle_visibility_btn != NULL
		? gtk_button_get_icon_name(GTK_BUTTON(data->preview_image_toggle_visibility_btn))
		: NULL;
	gboolean is_preview_enabled = g_strcmp0(icon_n, "view-conceal-symbolic") == 0 ? FALSE : TRUE;

	if (data->start_time_us > 0) {
		app_data->total_time = (double)(g_get_monotonic_time() - data->start_time_us) / 1000000.0;
	}

	char *result_img_path = finalize_output_images(data);

	if (result_img_path != NULL && check_file_exists(result_img_path, 0) == 1) {
		get_png_files(data->preview_image_files);

		const char *preview_rel_path = result_img_path;
		if (g_str_has_prefix(preview_rel_path, "./") || g_str_has_prefix(preview_rel_path, ".\\")) {
			preview_rel_path += 2;
		}

		set_current_image_index(preview_rel_path,
			data->preview_label_string, data->preview_image_files,
			data->preview_image_index, (int)(app_data->total_time + 0.5));

		const char *toast_msg = "Generation Completed!";
		gboolean toast_ok = TRUE;
		if (!data->gen_succeeded) {
			toast_msg = "Generation Interrupted/Failed!";
			toast_ok = FALSE;
		} else if (data->upscale_failed) {
			toast_msg = "Upscaling Interrupted/Failed!";
			toast_ok = FALSE;
		}

		if (is_preview_enabled && data->preview_image_files->len > 0) {
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), result_img_path);
			show_toast_notification(GTK_OVERLAY(data->main_overlay), toast_msg, TRUE, toast_ok);
		} else if (data->preview_image_files->len > 0) {
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), EMPTY_IMG_PATH);
			show_toast_notification(GTK_OVERLAY(data->main_overlay), toast_msg, TRUE, toast_ok);
		} else {
			g_printerr("[E] No images in 'outputs' directory.\n");
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), DEFAULT_IMG_PATH);
		}

		gtk_label_set_text(GTK_LABEL(data->preview_label), data->preview_label_string->str);
		PreviewImageData *preview_d = g_object_get_data(G_OBJECT(data->preview_image_widget), "preview-data");
		if (preview_d) {
			update_preview_metadata(preview_d);
			refresh_preview_gallery(preview_d);
		}
	} else {
		show_toast_notification(GTK_OVERLAY(data->main_overlay), "Generation Interrupted/Failed!", TRUE, FALSE);
		g_printerr("[E] Image generation ended without producing an image.\n");
		if (is_preview_enabled) {
			if (data->preview_image_files->len < 1) gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), DEFAULT_IMG_PATH);
		} else {
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), EMPTY_IMG_PATH);
		}
	}

	guint ckpt_sel = data->checkpoint_dd != NULL
		? gtk_drop_down_get_selected(GTK_DROP_DOWN(data->checkpoint_dd))
		: GTK_INVALID_LIST_POSITION;
	if (ckpt_sel == 0 || ckpt_sel == GTK_INVALID_LIST_POSITION) {
		gtk_button_set_label(GTK_BUTTON(data->gen_btn), "Select a checkpoint first.");
		gtk_widget_set_sensitive(GTK_WIDGET(data->gen_btn), FALSE);
	} else {
		gtk_button_set_label(GTK_BUTTON(data->gen_btn), "Add to Queue");
		gtk_widget_set_sensitive(GTK_WIDGET(data->gen_btn), TRUE);
	}
	g_free(result_img_path);
	gtk_widget_set_sensitive(GTK_WIDGET(data->halt_btn), FALSE);

	if (app_data->job_queue != NULL && !g_queue_is_empty(app_data->job_queue)) {
		GenerationSnapshotData *next_job = g_queue_pop_head(app_data->job_queue);
		guint queue_size = g_queue_get_length(app_data->job_queue);
		if (queue_size == 0) {
			gtk_widget_set_sensitive(GTK_WIDGET(data->cancel_all_btn), FALSE);
			gtk_widget_set_visible(data->queue_size_label, FALSE);
		} else {
			char label_text[32];
			g_snprintf(label_text, sizeof(label_text), "Queue: %u", queue_size);
			gtk_label_set_text(GTK_LABEL(data->queue_size_label), label_text);
		}
		generation_snapshot_free(data);
		start_generation(next_job);
	} else {
		gtk_label_set_text(GTK_LABEL(data->generation_label), "Ready");
		gtk_widget_set_sensitive(GTK_WIDGET(data->cancel_all_btn), FALSE);
		gtk_widget_set_visible(data->queue_size_label, FALSE);
		app_data->is_generating = FALSE;
		generation_snapshot_free(data);
	}
}

static void start_next_upscale(GenerationSnapshotData *data)
{
	if (data->saved_images == NULL || data->upscale_index >= data->saved_images->len) {
		finish_generation_job(data);
		return;
	}

	const char *input_path = g_ptr_array_index(data->saved_images, data->upscale_index);
	g_clear_pointer(&data->upscale_tmp_path, g_free);
	if (g_mkdir_with_parents(CACHE_PATH, 0700) != 0) {
		g_printerr("[E] Failed to create cache directory '%s'.\n", CACHE_PATH);
		data->upscale_failed = TRUE;
		finish_generation_job(data);
		return;
	}
	data->upscale_tmp_path = g_strdup_printf("%s/upscale_tmp.png", CACHE_PATH);

	char *upscale_script = gen_upscale_dgl_script(data, input_path, data->upscale_tmp_path);
	if (upscale_script == NULL) {
		g_clear_pointer(&data->upscale_tmp_path, g_free);
		data->upscale_failed = TRUE;
		finish_generation_job(data);
		return;
	}

	gtk_label_set_text(GTK_LABEL(data->generation_label), "Upscaling...");

	if (!launch_dgl_worker(data, upscale_script, TRUE, FALSE)) {
		g_clear_pointer(&data->upscale_tmp_path, g_free);
		data->upscale_failed = TRUE;
		finish_generation_job(data);
	}
}

static void on_step_complete(GenerationSnapshotData *data)
{
	if (data == NULL) return;

	g_mutex_lock(&data->app_data->progress_mutex);
	gboolean cancelled = data->app_data->cancel_requested;
	g_mutex_unlock(&data->app_data->progress_mutex);

	if (!data->is_upscaling_phase) {
		data->gen_succeeded = data->process_succeeded;
		if (data->saved_images != NULL) {
			for (gint i = (gint)data->saved_images->len - 1; i >= 0; i--) {
				const char *path = g_ptr_array_index(data->saved_images, (guint)i);
				if (path == NULL || check_file_exists(path, 0) != 1) {
					g_ptr_array_remove_index(data->saved_images, (guint)i);
				}
			}
		}
		if (data->gen_succeeded &&
		    has_selected_value(data->upscaler_filename) &&
		    data->saved_images != NULL &&
		    data->saved_images->len > 0) {
			if (cancelled) {
				data->upscale_failed = TRUE;
				finish_generation_job(data);
				return;
			}
			data->is_upscaling_phase = TRUE;
			data->upscale_index = 0;
			start_next_upscale(data);
			return;
		}
		finish_generation_job(data);
		return;
	}

	if (data->saved_images == NULL || data->upscale_index >= data->saved_images->len) {
		g_clear_pointer(&data->upscale_tmp_path, g_free);
		finish_generation_job(data);
		return;
	}

	const char *orig_path = g_ptr_array_index(data->saved_images, data->upscale_index);
	if (data->process_succeeded &&
	    orig_path != NULL &&
	    data->upscale_tmp_path != NULL &&
	    check_file_exists(data->upscale_tmp_path, 0) == 1) {
		GFile *src = g_file_new_for_path(data->upscale_tmp_path);
		GFile *dst = g_file_new_for_path(orig_path);
		GError *move_err = NULL;

		if (!g_file_move(src, dst, G_FILE_COPY_OVERWRITE, NULL, NULL, NULL, &move_err)) {
			g_printerr("Failed to replace '%s' with upscaled image: %s\n",
				orig_path, move_err ? move_err->message : "Unknown error");
			g_clear_error(&move_err);
			g_unlink(data->upscale_tmp_path);
			data->upscale_failed = TRUE;
		}

		g_object_unref(src);
		g_object_unref(dst);
	} else {
		if (data->upscale_tmp_path != NULL && check_file_exists(data->upscale_tmp_path, 0) == 1) {
			g_unlink(data->upscale_tmp_path);
		}
		data->upscale_failed = TRUE;
	}

	g_clear_pointer(&data->upscale_tmp_path, g_free);
	data->upscale_index++;

	if (!data->upscale_failed && data->upscale_index < data->saved_images->len) {
		if (cancelled) {
			data->upscale_failed = TRUE;
			finish_generation_job(data);
			return;
		}
		start_next_upscale(data);
		return;
	}

	finish_generation_job(data);
}

static void start_generation(gpointer user_data)
{
	GenerationSnapshotData *data = user_data;
	if (data == NULL) {
		g_printerr("[E] Data used to generate the images is corrupted.\nTry restarting the app or deleting the \".cache\" folder.\n");
		return;
	}
	gtk_label_set_text(GTK_LABEL(data->generation_label), "Loading Files...");
	gtk_widget_set_sensitive(GTK_WIDGET(data->halt_btn), TRUE);

	g_clear_pointer(&data->saved_images, g_ptr_array_unref);
	data->saved_images = g_ptr_array_new_with_free_func(g_free);
	g_clear_pointer(&data->upscale_tmp_path, g_free);
	data->upscale_index = 0;
	data->is_upscaling_phase = FALSE;
	data->gen_succeeded = FALSE;
	data->upscale_failed = FALSE;
	data->app_data->total_time = 0.0;
	data->start_time_us = g_get_monotonic_time();

	char *model_key = NULL;
	char *script_src = gen_dgl_script(data, &model_key);
	if (script_src == NULL) {
		g_free(model_key);
		finish_generation_job(data);
		return;
	}

	gboolean unload_before_run = (data->app_data->loaded_model_key != NULL &&
		g_strcmp0(data->app_data->loaded_model_key, model_key) != 0);

	if (!launch_dgl_worker(data, script_src, FALSE, unload_before_run)) {
		g_free(model_key);
		finish_generation_job(data);
		return;
	}

	g_free(data->app_data->loaded_model_key);
	data->app_data->loaded_model_key = model_key;
}

void prepare_gen_data(GtkWidget *gen_btn, gpointer user_data)
{
	GenerationData *data = user_data;

	if (data == NULL || data->app_data == NULL || data->app_data->job_queue == NULL) {
		g_printerr("[E] Data used to generate the images is corrupted.\nTry restarting the app or deleting the \".cache\" folder.\n");
		return;
	}

	AppStartData *app_data = data->app_data;

	char *ckpt_str = get_dd_selected_strdup(GTK_DROP_DOWN(data->checkpoint_dd), OPTIONAL_ITEMS);

	if (ckpt_str == NULL || strcmp(ckpt_str, OPTIONAL_ITEMS) == 0) {
		g_free(ckpt_str);
		g_warning("[W] No base model selected; generation cannot proceed");
		show_simple_message(data->win,
			"No base model selected",
			"No base model selected; generation cannot proceed!", 1
		);
		return;
	}

	GenerationSnapshotData *snapshot_data = g_new0 (GenerationSnapshotData, 1);

	snapshot_data->img2img_file_path = g_strdup(app_data->img2img_file_path ? app_data->img2img_file_path->str : OPTIONAL_ITEMS);

	snapshot_data->apply_lora_to_te_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->apply_lora_to_te_check));
	snapshot_data->chroma_dit_mask_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->chroma_dit_mask_check));
	snapshot_data->detector_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->detector_check));
	snapshot_data->inpaint_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->inpaint_check));
	snapshot_data->kontext_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->kontext_check));
	snapshot_data->llm_mode_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->llm_check));
	snapshot_data->mmap_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->mmap_check));
	snapshot_data->qwen_2_turbo_sigma_preset_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->qwen_2_turbo_sigma_preset_check));
	snapshot_data->qwen_zero_cond_t_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->qwen_zero_cond_t_check));
	snapshot_data->taesd_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->taesd_check));
	snapshot_data->update_cache_enabled = gtk_check_button_get_active(GTK_CHECK_BUTTON(data->update_cache_check));

	snapshot_data->detector_positive_prompt = get_text_buffer_strdup(data->detector_pos_p);
	snapshot_data->detector_negative_prompt = get_text_buffer_strdup(data->detector_neg_p);

	char *pos_adapters = NULL, *neg_adapters = NULL;
	get_adapters_strings(data->box_model_adapters_cards, &pos_adapters, &neg_adapters);

	snapshot_data->positive_adapters = pos_adapters;
	snapshot_data->negative_adapters = neg_adapters;

	snapshot_data->positive_prompt = get_text_buffer_strdup(data->pos_p);
	snapshot_data->negative_prompt = get_text_buffer_strdup(data->neg_p);

	snapshot_data->checkpoint_dd = data->checkpoint_dd;
	snapshot_data->checkpoint_filename = ckpt_str;
	snapshot_data->checkpoint_family_index = get_dd_selected_int(GTK_DROP_DOWN(data->checkpoint_family_dd), DEFAULT_CHECKPOINT_FAMILY);
	snapshot_data->detector_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->detector_dd), OPTIONAL_ITEMS);
	snapshot_data->vae_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->vae_dd), OPTIONAL_ITEMS);
	snapshot_data->cnet_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->cnet_dd), OPTIONAL_ITEMS);
	snapshot_data->upscaler_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->upscaler_dd), OPTIONAL_ITEMS);
	snapshot_data->clip_l_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->clip_l_dd), OPTIONAL_ITEMS);
	snapshot_data->clip_g_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->clip_g_dd), OPTIONAL_ITEMS);
	snapshot_data->text_enc_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->text_enc_dd), OPTIONAL_ITEMS);
	snapshot_data->llm_vision_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->llm_vision_dd), OPTIONAL_ITEMS);
	snapshot_data->tokenizer_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->tokenizer_dd), OPTIONAL_ITEMS);

	snapshot_data->hires_upscaler_index = get_dd_selected_int(GTK_DROP_DOWN(data->hires_upscaler_dd), DISABLED_OPT);
	snapshot_data->detector_confidence_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->detector_confidence_spin));
	snapshot_data->detector_denoise_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->detector_denoise_spin));
	snapshot_data->detector_inpaint_padding_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_inpaint_padding_spin));
	snapshot_data->detector_inpaint_size_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_inpaint_size_spin));
	snapshot_data->detector_input_size_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_input_size_spin));
	snapshot_data->detector_mask_blur_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_mask_blur_spin));
	snapshot_data->hires_scale_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->hires_scale_spin));
	snapshot_data->hires_steps_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->hires_steps_spin));
	snapshot_data->hires_denoise_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->hires_denoise_spin));
	snapshot_data->width_index = get_dd_selected_int(GTK_DROP_DOWN(data->width_dd), DEFAULT_SIZE);
	snapshot_data->height_index = get_dd_selected_int(GTK_DROP_DOWN(data->height_dd), DEFAULT_SIZE);
	snapshot_data->step_count_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->steps_spin));
	snapshot_data->batch_count_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->batch_count_spin));
	snapshot_data->sampler_index = get_dd_selected_int(GTK_DROP_DOWN(data->sampler_dd), DEFAULT_SAMPLER);
	snapshot_data->scheduler_index = get_dd_selected_int(GTK_DROP_DOWN(data->scheduler_dd), DEFAULT_SCHEDULER);
	snapshot_data->cfg_scale_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->cfg_spin));
	snapshot_data->denoise_strength_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->denoise_spin));
	snapshot_data->flow_shift_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->flow_shift_spin));

	GtkEditable *seed_entry_editable = gtk_editable_get_delegate(GTK_EDITABLE(data->seed_entry));
	if (seed_entry_editable == NULL) seed_entry_editable = GTK_EDITABLE(data->seed_entry);

	gint64 seed_value;
	gboolean is_seed_random = seed_entry_get_value(seed_entry_editable, &seed_value);
	snapshot_data->seed_value = seed_value;
	snapshot_data->is_seed_random = is_seed_random;

	snapshot_data->clip_skip_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->clip_skip_spin));
	snapshot_data->upscale_passes_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->upscale_passes_spin));
	snapshot_data->cnet_strength_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->cnet_strength_spin));
	snapshot_data->vae_tiling_index = get_dd_selected_int(GTK_DROP_DOWN(data->vae_tiling_dd), DEFAULT_MODELS);
	snapshot_data->flash_attn_value = app_data->flash_attn_value;
	snapshot_data->lora_apply_mode_value = app_data->lora_apply_mode_value;

	snapshot_data->model_runtime_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->model_runtime_backend_dd), DEFAULT_BACKEND);
	snapshot_data->model_param_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->model_parameter_backend_dd), DEFAULT_BACKEND);
	snapshot_data->te_runtime_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->te_runtime_backend_dd), DEFAULT_BACKEND);
	snapshot_data->te_param_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->te_parameter_backend_dd), DEFAULT_BACKEND);
	snapshot_data->vae_runtime_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->vae_runtime_backend_dd), DEFAULT_BACKEND);
	snapshot_data->vae_param_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->vae_parameter_backend_dd), DEFAULT_BACKEND);
	snapshot_data->cnet_runtime_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->cnet_runtime_backend_dd), DEFAULT_BACKEND);
	snapshot_data->cnet_param_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->cnet_parameter_backend_dd), DEFAULT_BACKEND);
	snapshot_data->upscaler_runtime_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->upscaler_runtime_backend_dd), DEFAULT_BACKEND);
	snapshot_data->upscaler_param_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->upscaler_parameter_backend_dd), DEFAULT_BACKEND);
	snapshot_data->detector_runtime_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->detector_runtime_backend_dd), DEFAULT_BACKEND);
	snapshot_data->detector_param_backend_index = get_dd_selected_int(GTK_DROP_DOWN(data->detector_parameter_backend_dd), DEFAULT_BACKEND);

	snapshot_data->preview_image_index = &app_data->preview_image_index;
	snapshot_data->preview_label_string = app_data->preview_label_string;
	snapshot_data->preview_image_files = app_data->preview_image_files;

	snapshot_data->preview_image_toggle_visibility_btn = data->preview_image_toggle_visibility_btn;
	snapshot_data->preview_image_widget = data->preview_image_widget;
	snapshot_data->preview_label = data->preview_label;
	snapshot_data->generation_label = data->generation_label;
	snapshot_data->queue_size_label = data->queue_size_label;
	snapshot_data->cancel_all_btn = data->cancel_all_btn;
	snapshot_data->gen_btn = gen_btn;
	snapshot_data->halt_btn = data->halt_btn;
	snapshot_data->main_overlay = data->main_overlay;
	snapshot_data->win = data->win;
	snapshot_data->app_data = app_data;

	if (!app_data->is_generating) {
		app_data->is_generating = TRUE;
		gtk_widget_set_visible(data->queue_size_label, FALSE);
		start_generation(snapshot_data);
	} else {
		g_queue_push_tail(app_data->job_queue, snapshot_data);
		guint queue_size = g_queue_get_length(app_data->job_queue);
		char label_text[32];
		g_snprintf(label_text, sizeof(label_text), "Queue: %u", queue_size);
		gtk_label_set_text(GTK_LABEL(data->queue_size_label), label_text);
		gtk_widget_set_visible(data->queue_size_label, TRUE);
		gtk_widget_set_sensitive(GTK_WIDGET(data->cancel_all_btn), TRUE);
	}
}
