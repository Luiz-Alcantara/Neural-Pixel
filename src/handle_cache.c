#include <stdio.h>
#include <sys/stat.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>
#include "file_utils.h"
#include "structs.h"
#include "constants.h"
#include "str_utils.h"
#include "widgets_cb.h"

void load_cache_fallback(gpointer user_data)
{
	AppStartData *data = user_data;
	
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
	data->mmap_bool = DISABLED_OPT;
	data->taesd_bool = DISABLED_OPT;
	data->update_cache_bool = ENABLED_OPT;
	data->sound_bool = ENABLED_OPT;
	data->verbose_bool = DISABLED_OPT;
	data->chroma_dit_mask_bool = ENABLED_OPT;
	data->qwen_zero_cond_t_bool = DISABLED_OPT;
	data->qwen_2_turbo_sigma_preset_bool = DISABLED_OPT;
	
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
	if (check_file_exists(CACHE_FILE_PATH, 1) != 1) {
		g_printerr("Error loading '%s', using default value(s).\n", CACHE_FILE_PATH);
		load_cache_fallback(user_data);
		return;
	}

	GError *error = NULL;
	GHashTable *config_table = load_ini_to_table(CACHE_FILE_PATH, &error);

	if (config_table) {
		AppStartData *data = user_data;
		
		get_png_files(data->preview_image_files);
		
		char *img_str = g_hash_table_lookup(config_table, "last_image_path");
		if (img_str && check_file_exists(img_str, 0) == 1) {
			set_current_image_index(img_str + 2, data->preview_label_string, data->preview_image_files, &data->preview_image_index, -1);
		} else {
			set_current_image_index(NULL, data->preview_label_string, data->preview_image_files, &data->preview_image_index, -1);
			g_printerr("Error loading image: The file '%s' is missing, corrupted, or invalid.\n", img_str);
		}
		
		char *checkpoint_str = g_hash_table_lookup(config_table, "checkpoint");
		if (checkpoint_str) {
			g_string_assign(data->checkpoint_string, checkpoint_str);
		} else {
			g_string_assign(data->checkpoint_string, OPTIONAL_ITEMS);
		}
		
		char *detector_str = g_hash_table_lookup(config_table, "detector");
		if (detector_str) {
			g_string_assign(data->detector_string, detector_str);
		} else {
			g_string_assign(data->detector_string, OPTIONAL_ITEMS);
		}
		
		char *vae_str = g_hash_table_lookup(config_table, "vae");
		if (vae_str) {
			g_string_assign(data->vae_string, vae_str);
		} else {
			g_string_assign(data->vae_string, OPTIONAL_ITEMS);
		}
		
		char *cnet_str = g_hash_table_lookup(config_table, "cnet");
		if (cnet_str) {
			g_string_assign(data->cnet_string, cnet_str);
		} else {
			g_string_assign(data->cnet_string, OPTIONAL_ITEMS);
		}
		
		char *upscaler_str = g_hash_table_lookup(config_table, "upscaler");
		if (upscaler_str) {
			g_string_assign(data->upscaler_string, upscaler_str);
		} else {
			g_string_assign(data->upscaler_string, OPTIONAL_ITEMS);
		}
		
		char *clip_l_str = g_hash_table_lookup(config_table, "clip_l");
		if (clip_l_str) {
			g_string_assign(data->clip_l_string, clip_l_str);
		} else {
			g_string_assign(data->clip_l_string, OPTIONAL_ITEMS);
		}
		
		char *clip_g_str = g_hash_table_lookup(config_table, "clip_g");
		if (clip_g_str) {
			g_string_assign(data->clip_g_string, clip_g_str);
		} else {
			g_string_assign(data->clip_g_string, OPTIONAL_ITEMS);
		}
		
		char *text_enc_str = g_hash_table_lookup(config_table, "text_enc");
		if (text_enc_str) {
			g_string_assign(data->text_enc_string, text_enc_str);
		} else {
			g_string_assign(data->text_enc_string, OPTIONAL_ITEMS);
		}
		
		char *llm_vision_str = g_hash_table_lookup(config_table, "llm_vision");
		if (llm_vision_str) {
			g_string_assign(data->llm_vision_string, llm_vision_str);
		} else {
			g_string_assign(data->llm_vision_string, OPTIONAL_ITEMS);
		}
		
		char *tokenizer_str = g_hash_table_lookup(config_table, "tokenizer");
		if (tokenizer_str) {
			g_string_assign(data->tokenizer_string, tokenizer_str);
		} else {
			g_string_assign(data->tokenizer_string, OPTIONAL_ITEMS);
		}

		char *checkpoint_family_index_str = g_hash_table_lookup(config_table, "checkpoint_family_index");
		if (checkpoint_family_index_str) {
			sscanf(checkpoint_family_index_str, "%d", &data->checkpoint_family_index);
		} else {
			data->checkpoint_family_index = DEFAULT_CHECKPOINT_FAMILY;
		}

		char *sampler_index_str = g_hash_table_lookup(config_table, "sampler_index");
		if (sampler_index_str) {
			sscanf(sampler_index_str, "%d", &data->sampler_index);
		} else {
			data->sampler_index = DEFAULT_SAMPLER;
		}
		
		char *scheduler_index_str = g_hash_table_lookup(config_table, "scheduler_index");
		if (scheduler_index_str) {
			sscanf(scheduler_index_str, "%d", &data->scheduler_index);
		} else {
			data->scheduler_index = DEFAULT_SCHEDULER;
		}
		
		char *img_width_index_str = g_hash_table_lookup(config_table, "img_width_index");
		if (img_width_index_str) {
			sscanf(img_width_index_str, "%d", &data->w_index);
		} else {
			data->w_index = DEFAULT_SIZE;
		}
		
		char *img_height_index_str = g_hash_table_lookup(config_table, "img_height_index");
		if (img_height_index_str) {
			sscanf(img_height_index_str, "%d", &data->h_index);
		} else {
			data->h_index = DEFAULT_SIZE;
		}
		
		char *n_steps_str = g_hash_table_lookup(config_table, "n_steps");
		if (n_steps_str) {
			char *endptr;
			data->steps_value = g_ascii_strtod(n_steps_str, &endptr);
		} else {
			data->steps_value = DEFAULT_N_STEPS;
		}
		
		char *batch_count_str = g_hash_table_lookup(config_table, "batch_count");
		if (batch_count_str) {
			char *endptr;
			data->batch_count_value = g_ascii_strtod(batch_count_str, &endptr);
		} else {
			data->batch_count_value = DEFAULT_BATCH_COUNT;
		}

		char *kontext_bool_str = g_hash_table_lookup(config_table, "kontext_bool");
		if (kontext_bool_str) {
			sscanf(kontext_bool_str, "%d", &data->kontext_bool);
		} else {
			data->kontext_bool = DISABLED_OPT;
		}
		
		char *detector_bool_str = g_hash_table_lookup(config_table, "detector_bool");
		if (detector_bool_str) {
			//Keep it disabled at startup for now.
			data->detector_bool = DISABLED_OPT;
		} else {
			data->detector_bool = DISABLED_OPT;
		}
		
		char *inpaint_bool_str = g_hash_table_lookup(config_table, "inpaint_bool");
		if (inpaint_bool_str) {
			//Keep it disabled at startup for now.
			data->inpaint_bool = DISABLED_OPT;
		} else {
			data->inpaint_bool = DISABLED_OPT;
		}
		
		char *llm_bool_str = g_hash_table_lookup(config_table, "llm_bool");
		if (llm_bool_str) {
			sscanf(llm_bool_str, "%d", &data->llm_bool);
		} else {
			data->llm_bool = DISABLED_OPT;
		}
		
		char *hires_upscaler_index_str = g_hash_table_lookup(config_table, "hires_upscaler_index");
		if (hires_upscaler_index_str) {
			sscanf(hires_upscaler_index_str, "%d", &data->hires_upscaler_index);
		} else {
			data->hires_upscaler_index = DISABLED_OPT;
		}
		
		char *detector_confidence_value_str = g_hash_table_lookup(config_table, "detector_confidence_value");
		if (detector_confidence_value_str) {
			char *endptr;
			data->detector_confidence_value = g_ascii_strtod(detector_confidence_value_str, &endptr);
		} else {
			data->detector_confidence_value = DEFAULT_DETECTOR_CONFIDENCE;
		}

		char *detector_denoise_value_str = g_hash_table_lookup(config_table, "detector_denoise_value");
		if (detector_denoise_value_str) {
			char *endptr;
			data->detector_denoise_value = g_ascii_strtod(detector_denoise_value_str, &endptr);
		} else {
			data->detector_denoise_value = DEFAULT_DETECTOR_DENOISE;
		}

		char *detector_inpaint_padding_value_str = g_hash_table_lookup(config_table, "detector_inpaint_padding_value");
		if (detector_inpaint_padding_value_str) {
			char *endptr;
			data->detector_inpaint_padding_value = g_ascii_strtod(detector_inpaint_padding_value_str, &endptr);
		} else {
			data->detector_inpaint_padding_value = DEFAULT_DETECTOR_INPAINT_PADDING;
		}

		char *detector_inpaint_size_value_str = g_hash_table_lookup(config_table, "detector_inpaint_size_value");
		if (detector_inpaint_size_value_str) {
			char *endptr;
			data->detector_inpaint_size_value = g_ascii_strtod(detector_inpaint_size_value_str, &endptr);
		} else {
			data->detector_inpaint_size_value = DEFAULT_DETECTOR_INPAINT_SIZE;
		}
		
		char *detector_input_size_value_str = g_hash_table_lookup(config_table, "detector_input_size_value");
		if (detector_input_size_value_str) {
			char *endptr;
			data->detector_input_size_value = g_ascii_strtod(detector_input_size_value_str, &endptr);
		} else {
			data->detector_input_size_value = DEFAULT_DETECTOR_INPUT_SIZE;
		}
		
		char *detector_mask_blur_value_str = g_hash_table_lookup(config_table, "detector_mask_blur_value");
		if (detector_mask_blur_value_str) {
			char *endptr;
			data->detector_mask_blur_value = g_ascii_strtod(detector_mask_blur_value_str, &endptr);
		} else {
			data->detector_mask_blur_value = DEFAULT_DETECTOR_MASK_BLUR;
		}
		
		char *hires_scale_value_str = g_hash_table_lookup(config_table, "hires_scale_value");
		if (hires_scale_value_str) {
			char *endptr;
			data->hires_scale_value = g_ascii_strtod(hires_scale_value_str, &endptr);
		} else {
			data->hires_scale_value = DEFAULT_HIRES_SCALE;
		}
		
		char *hires_steps_value_str = g_hash_table_lookup(config_table, "hires_steps_value");
		if (hires_steps_value_str) {
			char *endptr;
			data->hires_steps_value = g_ascii_strtod(hires_steps_value_str, &endptr);
		} else {
			data->hires_steps_value = DEFAULT_HIRES_STEPS;
		}
		
		char *hires_denoise_value_str = g_hash_table_lookup(config_table, "hires_denoise_value");
		if (hires_denoise_value_str) {
			char *endptr;
			data->hires_denoise_value = g_ascii_strtod(hires_denoise_value_str, &endptr);
		} else {
			data->hires_denoise_value = DEFAULT_HIRES_DENOISE_STR;
		}
		
		char *flash_attn_value_str = g_hash_table_lookup(config_table, "flash_attn_value");
		if (flash_attn_value_str) {
			sscanf(flash_attn_value_str, "%d", &data->flash_attn_value);
		} else {
			data->flash_attn_value = DISABLED_OPT;
		}
		
		char *vae_tiling_index_str = g_hash_table_lookup(config_table, "vae_tiling_index");
		if (vae_tiling_index_str) {
			sscanf(vae_tiling_index_str, "%d", &data->vae_tiling_index);
		} else {
			data->vae_tiling_index = DEFAULT_MODELS;
		}
		
		char *mmap_bool_str = g_hash_table_lookup(config_table, "mmap_bool");
		if (mmap_bool_str) {
			sscanf(mmap_bool_str, "%d", &data->mmap_bool);
		} else {
			data->mmap_bool = DISABLED_OPT;
		}
		
		char *taesd_bool_str = g_hash_table_lookup(config_table, "taesd_bool");
		if (taesd_bool_str) {
			sscanf(taesd_bool_str, "%d", &data->taesd_bool);
		} else {
			data->taesd_bool = DISABLED_OPT;
		}
		
		char *update_cache_bool_str = g_hash_table_lookup(config_table, "update_cache_bool");
		if (update_cache_bool_str) {
			sscanf(update_cache_bool_str, "%d", &data->update_cache_bool);
		} else {
			data->update_cache_bool = ENABLED_OPT;
		}
		
		char *sound_bool_str = g_hash_table_lookup(config_table, "sound_bool");
		if (sound_bool_str) {
			sscanf(sound_bool_str, "%d", &data->sound_bool);
		} else {
			data->sound_bool = ENABLED_OPT;
		}
		
		char *verbose_bool_str = g_hash_table_lookup(config_table, "verbose_bool");
		if (verbose_bool_str) {
			sscanf(verbose_bool_str, "%d", &data->verbose_bool);
		} else {
			data->verbose_bool = DISABLED_OPT;
		}

		char *chroma_dit_mask_bool_str = g_hash_table_lookup(config_table, "chroma_dit_mask_bool");
		if (chroma_dit_mask_bool_str) {
			sscanf(chroma_dit_mask_bool_str, "%d", &data->chroma_dit_mask_bool);
		} else {
			data->chroma_dit_mask_bool = ENABLED_OPT;
		}

		char *qwen_zero_cond_t_bool_str = g_hash_table_lookup(config_table, "qwen_zero_cond_t_bool");
		if (qwen_zero_cond_t_bool_str) {
			sscanf(qwen_zero_cond_t_bool_str, "%d", &data->qwen_zero_cond_t_bool);
		} else {
			data->qwen_zero_cond_t_bool = DISABLED_OPT;
		}

		char *qwen_2_turbo_sigma_preset_bool_str = g_hash_table_lookup(config_table, "qwen_2_turbo_sigma_preset_bool");
		if (qwen_2_turbo_sigma_preset_bool_str) {
			sscanf(qwen_2_turbo_sigma_preset_bool_str, "%d", &data->qwen_2_turbo_sigma_preset_bool);
		} else {
			data->qwen_2_turbo_sigma_preset_bool = DISABLED_OPT;
		}
		
		char *model_runtime_backend_index_str = g_hash_table_lookup(config_table, "model_runtime_backend_index");
		if (model_runtime_backend_index_str) {
			sscanf(model_runtime_backend_index_str, "%d", &data->model_runtime_backend_index);
		} else {
			data->model_runtime_backend_index = DEFAULT_BACKEND;
		}
		
		char *model_param_backend_index_str = g_hash_table_lookup(config_table, "model_param_backend_index");
		if (model_param_backend_index_str) {
			sscanf(model_param_backend_index_str, "%d", &data->model_param_backend_index);
		} else {
			data->model_param_backend_index = DEFAULT_BACKEND;
		}
		
		char *te_runtime_backend_index_str = g_hash_table_lookup(config_table, "te_runtime_backend_index");
		if (te_runtime_backend_index_str) {
			sscanf(te_runtime_backend_index_str, "%d", &data->te_runtime_backend_index);
		} else {
			data->te_runtime_backend_index = DEFAULT_BACKEND;
		}
		
		char *te_param_backend_index_str = g_hash_table_lookup(config_table, "te_param_backend_index");
		if (te_param_backend_index_str) {
			sscanf(te_param_backend_index_str, "%d", &data->te_param_backend_index);
		} else {
			data->te_param_backend_index = DEFAULT_BACKEND;
		}
		
		char *vae_runtime_backend_index_str = g_hash_table_lookup(config_table, "vae_runtime_backend_index");
		if (vae_runtime_backend_index_str) {
			sscanf(vae_runtime_backend_index_str, "%d", &data->vae_runtime_backend_index);
		} else {
			data->vae_runtime_backend_index = DEFAULT_BACKEND;
		}
		
		char *vae_param_backend_index_str = g_hash_table_lookup(config_table, "vae_param_backend_index");
		if (vae_param_backend_index_str) {
			sscanf(vae_param_backend_index_str, "%d", &data->vae_param_backend_index);
		} else {
			data->vae_param_backend_index = DEFAULT_BACKEND;
		}
		
		char *cnet_runtime_backend_index_str = g_hash_table_lookup(config_table, "cnet_runtime_backend_index");
		if (cnet_runtime_backend_index_str) {
			sscanf(cnet_runtime_backend_index_str, "%d", &data->cnet_runtime_backend_index);
		} else {
			data->cnet_runtime_backend_index = DEFAULT_BACKEND;
		}
		
		char *cnet_param_backend_index_str = g_hash_table_lookup(config_table, "cnet_param_backend_index");
		if (cnet_param_backend_index_str) {
			sscanf(cnet_param_backend_index_str, "%d", &data->cnet_param_backend_index);
		} else {
			data->cnet_param_backend_index = DEFAULT_BACKEND;
		}
		
		char *upscaler_runtime_backend_index_str = g_hash_table_lookup(config_table, "upscaler_runtime_backend_index");
		if (upscaler_runtime_backend_index_str) {
			sscanf(upscaler_runtime_backend_index_str, "%d", &data->upscaler_runtime_backend_index);
		} else {
			data->upscaler_runtime_backend_index = DEFAULT_BACKEND;
		}
		
		char *upscaler_param_backend_index_str = g_hash_table_lookup(config_table, "upscaler_param_backend_index");
		if (upscaler_param_backend_index_str) {
			sscanf(upscaler_param_backend_index_str, "%d", &data->upscaler_param_backend_index);
		} else {
			data->upscaler_param_backend_index = DEFAULT_BACKEND;
		}
		
		char *detector_runtime_backend_index_str = g_hash_table_lookup(config_table, "detector_runtime_backend_index");
		if (detector_runtime_backend_index_str) {
			sscanf(detector_runtime_backend_index_str, "%d", &data->detector_runtime_backend_index);
		} else {
			data->detector_runtime_backend_index = DEFAULT_BACKEND;
		}
		
		char *detector_param_backend_index_str = g_hash_table_lookup(config_table, "detector_param_backend_index");
		if (detector_param_backend_index_str) {
			sscanf(detector_param_backend_index_str, "%d", &data->detector_param_backend_index);
		} else {
			data->detector_param_backend_index = DEFAULT_BACKEND;
		}

		char *seed_str = g_hash_table_lookup(config_table, "seed");
		if (seed_str) {
			sscanf(seed_str, "%" G_GINT64_FORMAT, &data->seed_value);
		} else {
			data->seed_value = DEFAULT_SEED;
		}
		
		char *cfg_scale_str = g_hash_table_lookup(config_table, "cfg_scale");
		if (cfg_scale_str) {
			char *endptr;
			data->cfg_value = g_ascii_strtod(cfg_scale_str, &endptr);
		} else {
			data->cfg_value = DEFAULT_CFG;
		}
		
		char *cnet_strength_str = g_hash_table_lookup(config_table, "cnet_strength");
		if (cnet_strength_str) {
			char *endptr;
			data->cnet_value = g_ascii_strtod(cnet_strength_str, &endptr);
		} else {
			data->cnet_value = DEFAULT_CNET_STRENGTH;
		}
		
		char *denoise_strength_str = g_hash_table_lookup(config_table, "denoise_strength");
		if (denoise_strength_str) {
			char *endptr;
			data->denoise_value = g_ascii_strtod(denoise_strength_str, &endptr);
		} else {
			data->denoise_value = DEFAULT_DENOISE;
		}

		char *flow_shift_str = g_hash_table_lookup(config_table, "flow_shift");
		if (flow_shift_str) {
			char *endptr;
			data->flow_shift_value = g_ascii_strtod(flow_shift_str, &endptr);
		} else {
			data->flow_shift_value = DEFAULT_FLOW_SHIFT;
		}
		
		char *clip_skip_str = g_hash_table_lookup(config_table, "clip_skip");
		if (clip_skip_str) {
			char *endptr;
			data->clip_skip_value = g_ascii_strtod(clip_skip_str, &endptr);
		} else {
			data->clip_skip_value = DEFAULT_CLIP_SKIP;
		}
		
		char *repeat_upscale_str = g_hash_table_lookup(config_table, "repeat_upscale");
		if (repeat_upscale_str) {
			char *endptr;
			data->up_repeat_value = g_ascii_strtod(repeat_upscale_str, &endptr);
		} else {
			data->up_repeat_value = DEFAULT_RP_UPSCALE;
		}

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
	FILE *dpcf = g_fopen(".cache/detector_pp_cache", "wb");
	FILE *dncf = g_fopen(".cache/detector_np_cache", "wb");
	FILE *pcf = g_fopen(".cache/pp_cache", "wb");
	FILE *ncf = g_fopen(".cache/np_cache", "wb");
	FILE *cf = g_fopen(".cache/np_cache.ini", "wb");
	if (dpcf == NULL || dncf == NULL || pcf == NULL || ncf == NULL || cf == NULL) {
		if (dpcf) fclose(dpcf);
		if (dncf) fclose(dncf);
		if (pcf) fclose(pcf);
		if (ncf) fclose(ncf);
		if (cf) fclose(cf);
		g_printerr("Error updating cache. If the error persists, try deleting the '.cache' directory.\n");
		return;
	}

	fprintf(dpcf, "%s", data->detector_positive_prompt);
	fclose(dpcf);

	fprintf(dncf, "%s", data->detector_negative_prompt);
	fclose(dncf);

	fprintf(pcf, "%s%s", data->positive_prompt, data->positive_adapters);
	fclose(pcf);

	fprintf(ncf, "%s%s", data->negative_prompt, data->negative_adapters);
	fclose(ncf);

	if (data->batch_count_value > 1) {
		size_t result_img_len = strlen(data->output_path);
		char *bn = g_strndup(data->output_path, result_img_len - 9);
		fprintf(cf, "last_image_path=%s_%02d.png\n", bn, data->batch_count_value - 1);
		g_free(bn);
	} else {
		fprintf(cf, "last_image_path=%s\n", data->output_path);
	}
	
	fprintf(cf, "checkpoint=%s\n", data->checkpoint_filename);
	fprintf(cf, "detector=%s\n", data->detector_filename);
	fprintf(cf, "vae=%s\n", data->vae_filename);
	fprintf(cf, "cnet=%s\n", data->cnet_filename);
	fprintf(cf, "upscaler=%s\n", data->upscaler_filename);
	fprintf(cf, "clip_l=%s\n", data->clip_l_filename);
	fprintf(cf, "clip_g=%s\n", data->clip_g_filename);
	fprintf(cf, "text_enc=%s\n", data->text_enc_filename);
	fprintf(cf, "llm_vision=%s\n", data->llm_vision_filename);
	fprintf(cf, "tokenizer=%s\n", data->tokenizer_filename);
	fprintf(cf, "checkpoint_family_index=%d\n", data->checkpoint_family_index);
	fprintf(cf, "sampler_index=%d\n", data->sampler_index);
	fprintf(cf, "scheduler_index=%d\n", data->scheduler_index);
	fprintf(cf, "img_width_index=%d\n", data->width_index);
	fprintf(cf, "img_height_index=%d\n", data->height_index);
	fprintf(cf, "n_steps=%.1f\n", (float)data->step_count_value);
	fprintf(cf, "batch_count=%.1f\n", (float)data->batch_count_value);
	fprintf(cf, "kontext_bool=%d\n", data->kontext_enabled);
	fprintf(cf, "detector_bool=%d\n", data->detector_enabled);
	fprintf(cf, "inpaint_bool=%d\n", data->inpaint_enabled);
	fprintf(cf, "llm_bool=%d\n", data->llm_mode_enabled);
	fprintf(cf, "hires_upscaler_index=%d\n", data->hires_upscaler_index);
	fprintf(cf, "detector_confidence_value=%.2f\n", data->detector_confidence_value);
	fprintf(cf, "detector_denoise_value=%.2f\n", data->detector_denoise_value);
	fprintf(cf, "detector_inpaint_padding_value=%.1f\n", (float)data->detector_inpaint_padding_value);
	fprintf(cf, "detector_inpaint_size_value=%.1f\n", (float)data->detector_inpaint_size_value);
	fprintf(cf, "detector_input_size_value=%.1f\n", (float)data->detector_input_size_value);
	fprintf(cf, "detector_mask_blur_value=%.1f\n", (float)data->detector_mask_blur_value);
	fprintf(cf, "hires_scale_value=%.2f\n", data->hires_scale_value);
	fprintf(cf, "hires_steps_value=%.1f\n", (float)data->hires_steps_value);
	fprintf(cf, "hires_denoise_value=%.2f\n", data->hires_denoise_value);
	fprintf(cf, "flash_attn_value=%d\n", data->flash_attn_value);
	fprintf(cf, "vae_tiling_index=%d\n", data->vae_tiling_index);
	fprintf(cf, "mmap_bool=%d\n", data->mmap_enabled);
	fprintf(cf, "taesd_bool=%d\n", data->taesd_enabled);
	fprintf(cf, "update_cache_bool=%d\n", ENABLED_OPT);
	fprintf(cf, "sound_bool=%d\n", data->app_data ? data->app_data->sound_bool : ENABLED_OPT);
	fprintf(cf, "verbose_bool=%d\n", data->verbose_enabled);
	fprintf(cf, "chroma_dit_mask_bool=%d\n", data->chroma_dit_mask_enabled);
	fprintf(cf, "qwen_zero_cond_t_bool=%d\n", data->qwen_zero_cond_t_enabled);
	fprintf(cf, "qwen_2_turbo_sigma_preset_bool=%d\n", data->qwen_2_turbo_sigma_preset_enabled);
	fprintf(cf, "model_runtime_backend_index=%d\n", data->model_runtime_backend_index);
	fprintf(cf, "model_param_backend_index=%d\n", data->model_param_backend_index);
	fprintf(cf, "te_runtime_backend_index=%d\n", data->te_runtime_backend_index);
	fprintf(cf, "te_param_backend_index=%d\n", data->te_param_backend_index);
	fprintf(cf, "vae_runtime_backend_index=%d\n", data->vae_runtime_backend_index);
	fprintf(cf, "vae_param_backend_index=%d\n", data->vae_param_backend_index);
	fprintf(cf, "cnet_runtime_backend_index=%d\n", data->cnet_runtime_backend_index);
	fprintf(cf, "cnet_param_backend_index=%d\n", data->cnet_param_backend_index);
	fprintf(cf, "upscaler_runtime_backend_index=%d\n", data->upscaler_runtime_backend_index);
	fprintf(cf, "upscaler_param_backend_index=%d\n", data->upscaler_param_backend_index);
	fprintf(cf, "detector_runtime_backend_index=%d\n", data->detector_runtime_backend_index);
	fprintf(cf, "detector_param_backend_index=%d\n", data->detector_param_backend_index);
	g_fprintf(cf, "seed=%" G_GINT64_FORMAT "\n", data->is_seed_random ? -1 : data->seed_value);
	fprintf(cf, "cfg_scale=%.1f\n", data->cfg_scale_value);
	fprintf(cf, "cnet_strength=%.2f\n", data->cnet_strength_value);
	fprintf(cf, "denoise_strength=%.2f\n", data->denoise_strength_value);
	fprintf(cf, "flow_shift=%.1f\n", data->flow_shift_value);
	fprintf(cf, "clip_skip=%.1f\n", (float)data->clip_skip_value);
	fprintf(cf, "repeat_upscale=%.1f\n", (float)data->upscale_passes_value);
	fclose(cf);

	return;
}

void update_cache_bool(const char *key, gboolean enabled)
{
	if (check_file_exists(CACHE_FILE_PATH, 1) != 1) return;

	gchar *contents = NULL;
	if (!g_file_get_contents(CACHE_FILE_PATH, &contents, NULL, NULL)) return;

	gchar **lines = g_strsplit(contents, "\n", -1);
	g_free(contents);

	gchar *prefix = g_strdup_printf("%s=", key);
	GString *out = g_string_new(NULL);
	gboolean found = FALSE;

	for (gchar **l = lines; *l != NULL; l++) {
		if (**l == '\0' && *(l + 1) == NULL) break;
		if (g_str_has_prefix(*l, prefix)) {
			g_string_append_printf(out, "%s=%d\n", key, enabled ? ENABLED_OPT : DISABLED_OPT);
			found = TRUE;
		} else {
			g_string_append_printf(out, "%s\n", *l);
		}
	}

	if (!found) {
		g_string_append_printf(out, "%s=%d\n", key, enabled ? ENABLED_OPT : DISABLED_OPT);
	}

	g_file_set_contents(CACHE_FILE_PATH, out->str, -1, NULL);

	g_free(prefix);
	g_string_free(out, TRUE);
	g_strfreev(lines);
}
