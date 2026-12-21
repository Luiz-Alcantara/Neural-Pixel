#include <errno.h>
#include <stdio.h>
#include <sys/stat.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "file_utils.h"
#include "handle_cache.h"
#include "structs.h"
#include "constants.h"
#include "str_utils.h"
#include "widgets_cb.h"

static int parse_cache_int(GHashTable *table, const char *key, int default_val, int min_val, int max_val)
{
	const char *str = g_hash_table_lookup(table, key);
	if (str == NULL || *str == '\0') return default_val;

	char *endptr = NULL;
	errno = 0;
	gint64 val = g_ascii_strtoll(str, &endptr, 10);
	if (errno != 0 || endptr == str || *endptr != '\0' || val < min_val || val > max_val) {
		return default_val;
	}
	return (int)val;
}

static int parse_cache_bool(GHashTable *table, const char *key, int default_val)
{
	return parse_cache_int(table, key, default_val, DISABLED_OPT, ENABLED_OPT);
}

static gint64 parse_cache_int64(GHashTable *table, const char *key, gint64 default_val, gint64 min_val)
{
	const char *str = g_hash_table_lookup(table, key);
	if (str == NULL || *str == '\0') return default_val;

	gint64 val = 0;
	if (!g_ascii_string_to_signed(str, 10, min_val, G_MAXINT64, &val, NULL)) {
		return default_val;
	}
	return val;
}

static double parse_cache_double(GHashTable *table, const char *key, double default_val)
{
	const char *str = g_hash_table_lookup(table, key);
	if (str == NULL || *str == '\0') return default_val;

	char *endptr = NULL;
	errno = 0;
	double val = g_ascii_strtod(str, &endptr);
	if (errno != 0 || endptr == str || *endptr != '\0' || val != val) {
		return default_val;
	}
	return val;
}

static void assign_cache_string(GHashTable *table, const char *key, GString *target, const char *default_val)
{
	const char *str = g_hash_table_lookup(table, key);
	if (str != NULL && *str != '\0') {
		g_string_assign(target, str);
	} else {
		g_string_assign(target, default_val);
	}
}

static int parse_cache_list_index(GHashTable *table, const char *key, const char * const *list, size_t list_count, int default_val, gboolean *not_found)
{
	const char *str = g_hash_table_lookup(table, key);
	if (str != NULL && *str != '\0') {
		for (size_t i = 0; i + 1 < list_count && list[i] != NULL; i++) {
			if (strcmp(list[i], str) == 0) {
				return (int)i;
			}
		}
	}
	if (not_found != NULL) *not_found = TRUE;
	return default_val;
}

static const char *get_list_item_or_default(const char * const *list, size_t list_count, int index, int default_index)
{
	if (list_count > 1 && index >= 0 && (size_t)index < list_count - 1 && list[index] != NULL) {
		return list[index];
	}
	if (list_count > 1 && default_index >= 0 && (size_t)default_index < list_count - 1 && list[default_index] != NULL) {
		return list[default_index];
	}
	return OPTIONAL_ITEMS;
}

static void append_ini_double(GString *out, const char *key, const char *fmt, double value)
{
	char buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(buf, sizeof(buf), fmt, value);
	g_string_append_printf(out, "%s=%s\n", key, buf);
}

void load_cache_fallback(gpointer user_data)
{
	if (user_data == NULL) return;
	AppStartData *data = user_data;

	get_png_files(data->preview_image_files);
	set_current_image_index(NULL, data->preview_label_string, data->preview_image_files, &data->preview_image_index, -1);

	g_string_assign(data->checkpoint_string, OPTIONAL_ITEMS);
	g_string_assign(data->detector_string, OPTIONAL_ITEMS);
	g_string_assign(data->vae_string, OPTIONAL_ITEMS);
	g_string_assign(data->cnet_string, OPTIONAL_ITEMS);
	g_string_assign(data->upscaler_string, OPTIONAL_ITEMS);
	g_string_assign(data->clip_l_string, OPTIONAL_ITEMS);
	g_string_assign(data->clip_g_string, OPTIONAL_ITEMS);
	g_string_assign(data->text_enc_string, OPTIONAL_ITEMS);
	g_string_assign(data->llm_vision_string, OPTIONAL_ITEMS);
	g_string_assign(data->tokenizer_string, OPTIONAL_ITEMS);

	data->cache_items_reset = FALSE;
	data->checkpoint_family_index = DEFAULT_CHECKPOINT_FAMILY;
	data->sampler_index = DEFAULT_SAMPLER;
	data->scheduler_index = DEFAULT_SCHEDULER;
	data->w_index = DEFAULT_SIZE;
	data->h_index = DEFAULT_SIZE;
	data->steps_value = DEFAULT_N_STEPS;
	data->batch_count_value = DEFAULT_BATCH_COUNT;
	data->kontext_bool = DISABLED_OPT;
	data->detector_bool = DISABLED_OPT;
	data->inpaint_bool = DISABLED_OPT;
	data->llm_bool = DISABLED_OPT;
	data->hires_upscaler_index = DISABLED_OPT;
	data->flash_attn_value = DISABLED_OPT;
	data->lora_apply_mode_value = DISABLED_OPT;
	data->vae_tiling_index = DEFAULT_MODELS;
	data->mmap_bool = DISABLED_OPT;
	data->taesd_bool = DISABLED_OPT;
	data->update_cache_bool = ENABLED_OPT;
	data->apply_lora_to_te_bool = DISABLED_OPT;
	data->chroma_dit_mask_bool = ENABLED_OPT;
	data->qwen_zero_cond_t_bool = DISABLED_OPT;
	data->qwen_2_turbo_sigma_preset_bool = DISABLED_OPT;

	data->model_runtime_backend_index = DEFAULT_BACKEND;
	data->model_param_backend_index = DEFAULT_BACKEND;
	data->te_runtime_backend_index = DEFAULT_BACKEND;
	data->te_param_backend_index = DEFAULT_BACKEND;
	data->vae_runtime_backend_index = DEFAULT_BACKEND;
	data->vae_param_backend_index = DEFAULT_BACKEND;
	data->cnet_runtime_backend_index = DEFAULT_BACKEND;
	data->cnet_param_backend_index = DEFAULT_BACKEND;
	data->upscaler_runtime_backend_index = DEFAULT_BACKEND;
	data->upscaler_param_backend_index = DEFAULT_BACKEND;
	data->detector_runtime_backend_index = DEFAULT_BACKEND;
	data->detector_param_backend_index = DEFAULT_BACKEND;

	data->seed_value = DEFAULT_SEED;

	data->cfg_value = DEFAULT_CFG;
	data->cnet_value = DEFAULT_CNET_STRENGTH;
	data->denoise_value = DEFAULT_DENOISE;
	data->flow_shift_value = DEFAULT_FLOW_SHIFT;
	data->clip_skip_value = DEFAULT_CLIP_SKIP;
	data->up_repeat_value = DEFAULT_RP_UPSCALE;
	data->detector_confidence_value = DEFAULT_DETECTOR_CONFIDENCE;
	data->detector_denoise_value = DEFAULT_DETECTOR_DENOISE;
	data->detector_inpaint_padding_value = DEFAULT_DETECTOR_INPAINT_PADDING;
	data->detector_inpaint_size_value = DEFAULT_DETECTOR_INPAINT_SIZE;
	data->detector_input_size_value = DEFAULT_DETECTOR_INPUT_SIZE;
	data->detector_mask_blur_value = DEFAULT_DETECTOR_MASK_BLUR;
	data->hires_scale_value = DEFAULT_HIRES_SCALE;
	data->hires_steps_value = DEFAULT_HIRES_STEPS;
	data->hires_denoise_value = DEFAULT_HIRES_DENOISE_STR;
}

void load_cache(gpointer user_data)
{
	if (user_data == NULL) return;

	if (check_file_exists(CACHE_FILE_PATH, 1) != 1) {
		g_printerr("Error loading '%s', using default value(s).\n", CACHE_FILE_PATH);
		load_cache_fallback(user_data);
		return;
	}

	GError *error = NULL;
	GHashTable *config_table = load_ini_to_table(CACHE_FILE_PATH, &error);

	if (config_table) {
		AppStartData *data = user_data;
		int max_backend = (int)LIST_BACKENDS_COUNT - 2;

		get_png_files(data->preview_image_files);

		char *img_str = g_hash_table_lookup(config_table, "last_image_path");
		if (img_str && check_file_exists(img_str, 0) == 1) {
			const char *normalized_img = (g_str_has_prefix(img_str, "./") || g_str_has_prefix(img_str, ".\\")) ? img_str + 2 : img_str;
			set_current_image_index(normalized_img, data->preview_label_string, data->preview_image_files, &data->preview_image_index, -1);
		} else {
			set_current_image_index(NULL, data->preview_label_string, data->preview_image_files, &data->preview_image_index, -1);
			if (img_str) {
				g_printerr("Error loading image: The file '%s' is missing, corrupted, or invalid.\n", img_str);
			}
		}

		assign_cache_string(config_table, "checkpoint", data->checkpoint_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "detector", data->detector_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "vae", data->vae_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "cnet", data->cnet_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "upscaler", data->upscaler_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "clip_l", data->clip_l_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "clip_g", data->clip_g_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "text_enc", data->text_enc_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "llm_vision", data->llm_vision_string, OPTIONAL_ITEMS);
		assign_cache_string(config_table, "tokenizer", data->tokenizer_string, OPTIONAL_ITEMS);

		data->cache_items_reset = FALSE;
		data->checkpoint_family_index = parse_cache_list_index(config_table, "checkpoint_family", LIST_MODEL_FAMILIES, LIST_MODEL_FAMILIES_COUNT, DEFAULT_CHECKPOINT_FAMILY, &data->cache_items_reset);
		data->sampler_index = parse_cache_list_index(config_table, "sampler", LIST_SAMPLES, LIST_SAMPLES_COUNT, DEFAULT_SAMPLER, &data->cache_items_reset);
		data->scheduler_index = parse_cache_list_index(config_table, "scheduler", LIST_SCHEDULES, LIST_SCHEDULES_COUNT, DEFAULT_SCHEDULER, &data->cache_items_reset);
		data->w_index = parse_cache_int(config_table, "img_width_index", DEFAULT_SIZE, 0, (int)LIST_RESOLUTIONS_STR_COUNT - 2);
		data->h_index = parse_cache_int(config_table, "img_height_index", DEFAULT_SIZE, 0, (int)LIST_RESOLUTIONS_STR_COUNT - 2);

		data->steps_value = parse_cache_double(config_table, "n_steps", DEFAULT_N_STEPS);
		data->batch_count_value = parse_cache_double(config_table, "batch_count", DEFAULT_BATCH_COUNT);

		data->kontext_bool = parse_cache_bool(config_table, "kontext_bool", DISABLED_OPT);
		data->detector_bool = DISABLED_OPT;
		data->inpaint_bool = DISABLED_OPT;
		data->llm_bool = parse_cache_bool(config_table, "llm_bool", DISABLED_OPT);
		data->hires_upscaler_index = parse_cache_list_index(config_table, "hires_upscaler", LIST_HIRES_UPSCALERS, LIST_HIRES_UPSCALERS_COUNT, DISABLED_OPT, &data->cache_items_reset);

		data->detector_confidence_value = parse_cache_double(config_table, "detector_confidence_value", DEFAULT_DETECTOR_CONFIDENCE);
		data->detector_denoise_value = parse_cache_double(config_table, "detector_denoise_value", DEFAULT_DETECTOR_DENOISE);
		data->detector_inpaint_padding_value = parse_cache_double(config_table, "detector_inpaint_padding_value", DEFAULT_DETECTOR_INPAINT_PADDING);
		data->detector_inpaint_size_value = parse_cache_double(config_table, "detector_inpaint_size_value", DEFAULT_DETECTOR_INPAINT_SIZE);
		data->detector_input_size_value = parse_cache_double(config_table, "detector_input_size_value", DEFAULT_DETECTOR_INPUT_SIZE);
		data->detector_mask_blur_value = parse_cache_double(config_table, "detector_mask_blur_value", DEFAULT_DETECTOR_MASK_BLUR);
		data->hires_scale_value = parse_cache_double(config_table, "hires_scale_value", DEFAULT_HIRES_SCALE);
		data->hires_steps_value = parse_cache_double(config_table, "hires_steps_value", DEFAULT_HIRES_STEPS);
		data->hires_denoise_value = parse_cache_double(config_table, "hires_denoise_value", DEFAULT_HIRES_DENOISE_STR);

		data->flash_attn_value = parse_cache_int(config_table, "flash_attn_value", DISABLED_OPT, 0, 2);
		data->lora_apply_mode_value = parse_cache_int(config_table, "lora_apply_mode_value", DISABLED_OPT, 0, 2);
		data->vae_tiling_index = parse_cache_int(config_table, "vae_tiling_index", DEFAULT_MODELS, 0, (int)LIST_VAE_TILE_SIZES_COUNT - 2);
		data->mmap_bool = parse_cache_bool(config_table, "mmap_bool", DISABLED_OPT);
		data->taesd_bool = parse_cache_bool(config_table, "taesd_bool", DISABLED_OPT);
		data->update_cache_bool = parse_cache_bool(config_table, "update_cache_bool", ENABLED_OPT);
		data->apply_lora_to_te_bool = parse_cache_bool(config_table, "apply_lora_to_te_bool", DISABLED_OPT);
		data->chroma_dit_mask_bool = parse_cache_bool(config_table, "chroma_dit_mask_bool", ENABLED_OPT);
		data->qwen_zero_cond_t_bool = parse_cache_bool(config_table, "qwen_zero_cond_t_bool", DISABLED_OPT);
		data->qwen_2_turbo_sigma_preset_bool = parse_cache_bool(config_table, "qwen_2_turbo_sigma_preset_bool", DISABLED_OPT);

		data->model_runtime_backend_index = parse_cache_int(config_table, "model_runtime_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->model_param_backend_index = parse_cache_int(config_table, "model_param_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->te_runtime_backend_index = parse_cache_int(config_table, "te_runtime_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->te_param_backend_index = parse_cache_int(config_table, "te_param_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->vae_runtime_backend_index = parse_cache_int(config_table, "vae_runtime_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->vae_param_backend_index = parse_cache_int(config_table, "vae_param_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->cnet_runtime_backend_index = parse_cache_int(config_table, "cnet_runtime_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->cnet_param_backend_index = parse_cache_int(config_table, "cnet_param_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->upscaler_runtime_backend_index = parse_cache_int(config_table, "upscaler_runtime_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->upscaler_param_backend_index = parse_cache_int(config_table, "upscaler_param_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->detector_runtime_backend_index = parse_cache_int(config_table, "detector_runtime_backend_index", DEFAULT_BACKEND, 0, max_backend);
		data->detector_param_backend_index = parse_cache_int(config_table, "detector_param_backend_index", DEFAULT_BACKEND, 0, max_backend);

		data->seed_value = parse_cache_int64(config_table, "seed", DEFAULT_SEED, -1);
		data->cfg_value = parse_cache_double(config_table, "cfg_scale", DEFAULT_CFG);
		data->cnet_value = parse_cache_double(config_table, "cnet_strength", DEFAULT_CNET_STRENGTH);
		data->denoise_value = parse_cache_double(config_table, "denoise_strength", DEFAULT_DENOISE);
		data->flow_shift_value = parse_cache_double(config_table, "flow_shift", DEFAULT_FLOW_SHIFT);
		data->clip_skip_value = parse_cache_double(config_table, "clip_skip", DEFAULT_CLIP_SKIP);
		data->up_repeat_value = parse_cache_double(config_table, "repeat_upscale", DEFAULT_RP_UPSCALE);
	} else {
		if (error) {
			g_printerr("Failed to load '%s': %s.\n", CACHE_FILE_PATH, error->message);
			g_error_free(error);
		} else {
			g_printerr("Error loading '%s', using default value(s).\n", CACHE_FILE_PATH);
		}
		load_cache_fallback(user_data);
	}

	if (config_table) g_hash_table_destroy(config_table);
}

void load_prefs_cache_fallback(gpointer user_data)
{
	if (user_data == NULL) return;
	AppStartData *data = user_data;

	data->sound_bool = ENABLED_OPT;
	data->verbose_bool = DISABLED_OPT;
	data->img2img_expanded_bool = DISABLED_OPT;
	data->detector_pos_expanded_bool = DISABLED_OPT;
	data->detector_neg_expanded_bool = DISABLED_OPT;
	data->pos_expanded_bool = ENABLED_OPT;
	data->neg_expanded_bool = ENABLED_OPT;
	data->model_adapters_expanded_bool = ENABLED_OPT;
	data->addons_expanded_bool = DISABLED_OPT;
	data->extra_opts_expanded_bool = DISABLED_OPT;
}

void load_prefs_cache(gpointer user_data)
{
	if (user_data == NULL) return;

	if (check_file_exists(PREFS_CACHE_FILE_PATH, 1) != 1) {
		g_printerr("Error loading '%s', using default value(s).\n", PREFS_CACHE_FILE_PATH);
		load_prefs_cache_fallback(user_data);
		return;
	}

	GError *error = NULL;
	GHashTable *prefs_table = load_ini_to_table(PREFS_CACHE_FILE_PATH, &error);

	if (prefs_table) {
		AppStartData *data = user_data;

		data->sound_bool = parse_cache_bool(prefs_table, "sound_bool", ENABLED_OPT);
		data->verbose_bool = parse_cache_bool(prefs_table, "verbose_bool", DISABLED_OPT);
		data->img2img_expanded_bool = parse_cache_bool(prefs_table, "img2img_expanded_bool", DISABLED_OPT);
		data->detector_pos_expanded_bool = parse_cache_bool(prefs_table, "detector_pos_expanded_bool", DISABLED_OPT);
		data->detector_neg_expanded_bool = parse_cache_bool(prefs_table, "detector_neg_expanded_bool", DISABLED_OPT);
		data->pos_expanded_bool = parse_cache_bool(prefs_table, "pos_expanded_bool", ENABLED_OPT);
		data->neg_expanded_bool = parse_cache_bool(prefs_table, "neg_expanded_bool", ENABLED_OPT);
		data->model_adapters_expanded_bool = parse_cache_bool(prefs_table, "model_adapters_expanded_bool", ENABLED_OPT);
		data->addons_expanded_bool = parse_cache_bool(prefs_table, "addons_expanded_bool", DISABLED_OPT);
		data->extra_opts_expanded_bool = parse_cache_bool(prefs_table, "extra_opts_expanded_bool", DISABLED_OPT);
	} else {
		if (error) {
			g_printerr("Failed to load '%s': %s.\n", PREFS_CACHE_FILE_PATH, error->message);
			g_error_free(error);
		} else {
			g_printerr("Error loading '%s', using default value(s).\n", PREFS_CACHE_FILE_PATH);
		}
		load_prefs_cache_fallback(user_data);
	}

	if (prefs_table) g_hash_table_destroy(prefs_table);
}

void load_prompt_text(GtkTextBuffer *text_buffer, GtkWidget *box_model_adapters_cards, GtkWidget *lora_dd, GtkWidget *embedding_dd, const char *prompt_file_path, const char *default_prompt, int negative)
{
	gchar *file_cont = NULL;
	gsize cont_len = 0;
	GError *error = NULL;

	if (check_file_exists(prompt_file_path, 1) && g_file_get_contents(prompt_file_path, &file_cont, &cont_len, &error)) {
		if (g_utf8_validate(file_cont, cont_len, NULL)) {
			if (box_model_adapters_cards == NULL) {
				gtk_text_buffer_set_text(text_buffer, file_cont, -1);
			} else {
				if (negative == 1) {
					char *clean_prompt = extract_adapters_from_prompt(GTK_BOX(box_model_adapters_cards), embedding_dd, 0, 1, file_cont);
					gtk_text_buffer_set_text(text_buffer, clean_prompt, -1);
					g_free(clean_prompt);
				} else {
					char *tmp_prompt = extract_adapters_from_prompt(GTK_BOX(box_model_adapters_cards), lora_dd, 1, 0, file_cont);
					char *clean_prompt = extract_adapters_from_prompt(GTK_BOX(box_model_adapters_cards), embedding_dd, 0, 0, tmp_prompt);
					g_free(tmp_prompt);

					gtk_text_buffer_set_text(text_buffer, clean_prompt, -1);
					g_free(clean_prompt);
				}
			}
		} else {
			g_printerr("File '%s' is not valid UTF-8.\n", prompt_file_path);
			gtk_text_buffer_set_text(text_buffer, default_prompt, -1);
		}
		g_free(file_cont);
	} else {
		if (error) g_printerr("Failed to load '%s': %s.\n", prompt_file_path, error->message);
		g_clear_error(&error);
		gtk_text_buffer_set_text (text_buffer, default_prompt, -1);
	}
}

void update_cache(GenerationSnapshotData *data)
{
	if (data == NULL) return;

	if (g_mkdir_with_parents(CACHE_PATH, 0700) != 0) {
		g_printerr("Error updating cache. If the error persists, try deleting the '.cache' directory.\n");
		return;
	}

	const char *dpp = data->detector_positive_prompt ? data->detector_positive_prompt : "";
	const char *dnp = data->detector_negative_prompt ? data->detector_negative_prompt : "";
	const char *pp = data->positive_prompt ? data->positive_prompt : "";
	const char *pa = data->positive_adapters ? data->positive_adapters : "";
	const char *np = data->negative_prompt ? data->negative_prompt : "";
	const char *na = data->negative_adapters ? data->negative_adapters : "";

	gchar *full_pp = g_strconcat(pp, pa, NULL);
	gchar *full_np = g_strconcat(np, na, NULL);

	gboolean ok = g_file_set_contents(".cache/detector_pp_cache", dpp, -1, NULL) &&
	              g_file_set_contents(".cache/detector_np_cache", dnp, -1, NULL) &&
	              g_file_set_contents(".cache/pp_cache", full_pp, -1, NULL) &&
	              g_file_set_contents(".cache/np_cache", full_np, -1, NULL);

	g_free(full_pp);
	g_free(full_np);

	if (!ok) {
		g_printerr("Error updating cache. If the error persists, try deleting the '.cache' directory.\n");
		return;
	}

	GString *out = g_string_new(NULL);
	const char *out_path = data->output_path ? data->output_path : DEFAULT_IMG_PATH;
	size_t result_img_len = strlen(out_path);

	if (data->batch_count_value > 1 && result_img_len > 9) {
		char *bn = g_strndup(out_path, result_img_len - 9);
		g_string_append_printf(out, "last_image_path=%s_%02d.png\n", bn, data->batch_count_value - 1);
		g_free(bn);
	} else {
		g_string_append_printf(out, "last_image_path=%s\n", out_path);
	}

	g_string_append_printf(out, "checkpoint=%s\n", data->checkpoint_filename ? data->checkpoint_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "detector=%s\n", data->detector_filename ? data->detector_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "vae=%s\n", data->vae_filename ? data->vae_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "cnet=%s\n", data->cnet_filename ? data->cnet_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "upscaler=%s\n", data->upscaler_filename ? data->upscaler_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "clip_l=%s\n", data->clip_l_filename ? data->clip_l_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "clip_g=%s\n", data->clip_g_filename ? data->clip_g_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "text_enc=%s\n", data->text_enc_filename ? data->text_enc_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "llm_vision=%s\n", data->llm_vision_filename ? data->llm_vision_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "tokenizer=%s\n", data->tokenizer_filename ? data->tokenizer_filename : OPTIONAL_ITEMS);
	g_string_append_printf(out, "checkpoint_family=%s\n", get_list_item_or_default(LIST_MODEL_FAMILIES, LIST_MODEL_FAMILIES_COUNT, data->checkpoint_family_index, DEFAULT_CHECKPOINT_FAMILY));
	g_string_append_printf(out, "sampler=%s\n", get_list_item_or_default(LIST_SAMPLES, LIST_SAMPLES_COUNT, data->sampler_index, DEFAULT_SAMPLER));
	g_string_append_printf(out, "scheduler=%s\n", get_list_item_or_default(LIST_SCHEDULES, LIST_SCHEDULES_COUNT, data->scheduler_index, DEFAULT_SCHEDULER));
	g_string_append_printf(out, "img_width_index=%d\n", data->width_index);
	g_string_append_printf(out, "img_height_index=%d\n", data->height_index);
	append_ini_double(out, "n_steps", "%.1f", (double)data->step_count_value);
	append_ini_double(out, "batch_count", "%.1f", (double)data->batch_count_value);
	g_string_append_printf(out, "kontext_bool=%d\n", data->kontext_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "detector_bool=%d\n", data->detector_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "inpaint_bool=%d\n", data->inpaint_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "llm_bool=%d\n", data->llm_mode_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "hires_upscaler=%s\n", get_list_item_or_default(LIST_HIRES_UPSCALERS, LIST_HIRES_UPSCALERS_COUNT, data->hires_upscaler_index, DISABLED_OPT));
	append_ini_double(out, "detector_confidence_value", "%.2f", data->detector_confidence_value);
	append_ini_double(out, "detector_denoise_value", "%.2f", data->detector_denoise_value);
	append_ini_double(out, "detector_inpaint_padding_value", "%.1f", (double)data->detector_inpaint_padding_value);
	append_ini_double(out, "detector_inpaint_size_value", "%.1f", (double)data->detector_inpaint_size_value);
	append_ini_double(out, "detector_input_size_value", "%.1f", (double)data->detector_input_size_value);
	append_ini_double(out, "detector_mask_blur_value", "%.1f", (double)data->detector_mask_blur_value);
	append_ini_double(out, "hires_scale_value", "%.2f", data->hires_scale_value);
	append_ini_double(out, "hires_steps_value", "%.1f", (double)data->hires_steps_value);
	append_ini_double(out, "hires_denoise_value", "%.2f", data->hires_denoise_value);
	g_string_append_printf(out, "flash_attn_value=%d\n", data->flash_attn_value);
	g_string_append_printf(out, "lora_apply_mode_value=%d\n", data->lora_apply_mode_value);
	g_string_append_printf(out, "vae_tiling_index=%d\n", data->vae_tiling_index);
	g_string_append_printf(out, "mmap_bool=%d\n", data->mmap_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "taesd_bool=%d\n", data->taesd_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "update_cache_bool=%d\n", ENABLED_OPT);
	g_string_append_printf(out, "apply_lora_to_te_bool=%d\n", data->apply_lora_to_te_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "chroma_dit_mask_bool=%d\n", data->chroma_dit_mask_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "qwen_zero_cond_t_bool=%d\n", data->qwen_zero_cond_t_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "qwen_2_turbo_sigma_preset_bool=%d\n", data->qwen_2_turbo_sigma_preset_enabled ? ENABLED_OPT : DISABLED_OPT);
	g_string_append_printf(out, "model_runtime_backend_index=%d\n", data->model_runtime_backend_index);
	g_string_append_printf(out, "model_param_backend_index=%d\n", data->model_param_backend_index);
	g_string_append_printf(out, "te_runtime_backend_index=%d\n", data->te_runtime_backend_index);
	g_string_append_printf(out, "te_param_backend_index=%d\n", data->te_param_backend_index);
	g_string_append_printf(out, "vae_runtime_backend_index=%d\n", data->vae_runtime_backend_index);
	g_string_append_printf(out, "vae_param_backend_index=%d\n", data->vae_param_backend_index);
	g_string_append_printf(out, "cnet_runtime_backend_index=%d\n", data->cnet_runtime_backend_index);
	g_string_append_printf(out, "cnet_param_backend_index=%d\n", data->cnet_param_backend_index);
	g_string_append_printf(out, "upscaler_runtime_backend_index=%d\n", data->upscaler_runtime_backend_index);
	g_string_append_printf(out, "upscaler_param_backend_index=%d\n", data->upscaler_param_backend_index);
	g_string_append_printf(out, "detector_runtime_backend_index=%d\n", data->detector_runtime_backend_index);
	g_string_append_printf(out, "detector_param_backend_index=%d\n", data->detector_param_backend_index);
	g_string_append_printf(out, "seed=%" G_GINT64_FORMAT "\n", data->is_seed_random ? -1 : data->seed_value);
	append_ini_double(out, "cfg_scale", "%.1f", data->cfg_scale_value);
	append_ini_double(out, "cnet_strength", "%.2f", data->cnet_strength_value);
	append_ini_double(out, "denoise_strength", "%.2f", data->denoise_strength_value);
	append_ini_double(out, "flow_shift", "%.1f", data->flow_shift_value);
	append_ini_double(out, "clip_skip", "%.1f", (double)data->clip_skip_value);
	append_ini_double(out, "repeat_upscale", "%.1f", (double)data->upscale_passes_value);

	if (!g_file_set_contents(CACHE_FILE_PATH, out->str, -1, NULL)) {
		g_printerr("Error updating cache. If the error persists, try deleting the '.cache' directory.\n");
	}

	g_string_free(out, TRUE);
}

void update_prefs_cache_bool(const char *key, gboolean enabled)
{
	if (key == NULL || key[0] == '\0') return;
	if (check_file_exists(PREFS_CACHE_FILE_PATH, 1) != 1) return;

	gchar *contents = NULL;
	if (!g_file_get_contents(PREFS_CACHE_FILE_PATH, &contents, NULL, NULL)) return;

	gchar **lines = g_strsplit(contents, "\n", -1);
	g_free(contents);

	size_t target_key_len = strlen(key);
	GString *out = g_string_new(NULL);
	gboolean found = FALSE;

	for (gchar **l = lines; *l != NULL; l++) {
		gchar *line = g_strstrip(*l);
		if (*line == '\0') continue;

		gchar *eq = strchr(line, '=');
		if (eq != NULL) {
			size_t key_len = (size_t)(eq - line);
			while (key_len > 0 && g_ascii_isspace(line[key_len - 1])) key_len--;
			if (key_len == target_key_len && strncmp(line, key, key_len) == 0) {
				if (!found) {
					g_string_append_printf(out, "%s=%d\n", key, enabled ? ENABLED_OPT : DISABLED_OPT);
					found = TRUE;
				}
				continue;
			}
		}

		g_string_append_printf(out, "%s\n", line);
	}

	if (!found) {
		g_string_append_printf(out, "%s=%d\n", key, enabled ? ENABLED_OPT : DISABLED_OPT);
	}

	GError *error = NULL;
	if (!g_file_set_contents(PREFS_CACHE_FILE_PATH, out->str, -1, &error)) {
		g_printerr("Error updating '%s': %s.\n", PREFS_CACHE_FILE_PATH, error ? error->message : "unknown error");
		g_clear_error(&error);
	}

	g_string_free(out, TRUE);
	g_strfreev(lines);
}
