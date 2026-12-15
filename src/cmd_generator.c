#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <gtk/gtk.h>
#include "cmd_generator.h"
#include "constants.h"
#include "file_utils.h"
#include "structs.h"
#include "handle_cache.h"
#include "str_utils.h"
#include "widgets_cb.h"

static gboolean is_selected_value(const char *value)
{
	return value != NULL && value[0] != '\0' && strcmp(value, OPTIONAL_ITEMS) != 0;
}

static gboolean has_input_image(const GenerationSnapshotData *data)
{
	return is_selected_value(data->img2img_file_path);
}

static gboolean is_adetailer_active(const GenerationSnapshotData *data, gboolean allow_controlnet)
{
	if (!data->detector_enabled || !has_input_image(data) || !is_selected_value(data->detector_filename)) {
		return FALSE;
	}
	if (allow_controlnet && is_selected_value(data->cnet_filename)) {
		return FALSE;
	}
	return TRUE;
}

static gboolean has_gguf_extension(const char *filename)
{
	if (filename == NULL) return FALSE;
	size_t len = strlen(filename);
	return len > 5 && g_ascii_strcasecmp(filename + len - 5, ".gguf") == 0;
}

static int sanitize_backend_selection(int selected_index)
{
	if (selected_index >= 0 && (size_t)selected_index < LIST_BACKENDS_COUNT - 1) return selected_index;
	g_warning("[W] Invalid backend index %d; falling back to default backend (index 0)\n", selected_index);
	return 0;
}

static void append_arg(GPtrArray *cmd, const char *arg)
{
	g_ptr_array_add(cmd, g_strdup(arg));
}

static void append_arg_pair(GPtrArray *cmd, const char *flag, const char *value)
{
	g_ptr_array_add(cmd, g_strdup(flag));
	g_ptr_array_add(cmd, g_strdup(value));
}

static void append_arg_path(GPtrArray *cmd, const char *flag, const char *dir, const char *filename)
{
	g_ptr_array_add(cmd, g_strdup(flag));
	g_ptr_array_add(cmd, g_strdup_printf("%s/%s", dir, filename));
}

static void append_executable_and_mode(GenerationSnapshotData *data, gboolean allow_controlnet)
{
	#ifdef G_OS_WIN32
		gchar *current_dir = g_get_current_dir();
		g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%s\\sd", current_dir));
		g_free(current_dir);
	#else
		append_arg(data->sd_cmd_array, "./sd");
	#endif

	append_arg_pair(data->sd_cmd_array, "--mode",
		is_adetailer_active(data, allow_controlnet) ? "adetailer" : "img_gen");
}

static void append_base_model(GenerationSnapshotData *data, const char *flag, const char *family_name)
{
	if (is_selected_value(data->checkpoint_filename)) {
		append_arg_path(data->sd_cmd_array, flag, CHECKPOINTS_PATH, data->checkpoint_filename);
	} else {
		g_warning("[W] %s requires %s, but no base model is selected.\n", family_name, flag);
	}
}

static void append_vae(GenerationSnapshotData *data, gboolean warn_if_missing, const char *family_name, const char *missing_note)
{
	if (is_selected_value(data->vae_filename)) {
		append_arg_path(data->sd_cmd_array, "--vae", VAES_PATH, data->vae_filename);
	} else if (warn_if_missing) {
		if (missing_note != NULL) {
			g_warning("[W] %s normally requires --vae (%s), but no VAE is selected.\n", family_name, missing_note);
		} else {
			g_warning("[W] %s requires --vae, but no VAE is selected.\n", family_name);
		}
	}
}

static void append_text_encoder(GenerationSnapshotData *data, const char *flag, gboolean warn_if_missing, const char *family_name)
{
	if (is_selected_value(data->text_enc_filename)) {
		append_arg_path(data->sd_cmd_array, flag, TEXT_ENCODERS_PATH, data->text_enc_filename);
	} else if (warn_if_missing) {
		g_warning("[W] %s requires %s, but no text encoder is selected.\n", family_name, flag);
	}
}

static void append_clip_l(GenerationSnapshotData *data, gboolean warn_if_missing, const char *family_name)
{
	if (is_selected_value(data->clip_l_filename)) {
		append_arg_path(data->sd_cmd_array, "--clip_l", CLIPS_PATH, data->clip_l_filename);
	} else if (warn_if_missing) {
		g_warning("[W] %s requires --clip_l, but no CLIP-L model is selected.\n", family_name);
	}
}

static void append_clip_g(GenerationSnapshotData *data, gboolean warn_if_missing, const char *family_name)
{
	if (is_selected_value(data->clip_g_filename)) {
		append_arg_path(data->sd_cmd_array, "--clip_g", CLIPS_PATH, data->clip_g_filename);
	} else if (warn_if_missing) {
		g_warning("[W] %s requires --clip_g, but no CLIP-G model is selected.\n", family_name);
	}
}

static void append_llm_vision(GenerationSnapshotData *data, gboolean warn_if_gguf_edit, const char *family_name)
{
	if (is_selected_value(data->llm_vision_filename)) {
		append_arg_path(data->sd_cmd_array, "--llm_vision", LLM_VISION_PATH, data->llm_vision_filename);
	} else if (warn_if_gguf_edit && has_input_image(data) && has_gguf_extension(data->text_enc_filename)) {
		g_warning("[W] %s image editing with a GGUF text encoder requires --llm_vision, but none is selected.\n", family_name);
	}
}

static void append_tokenizer(GenerationSnapshotData *data)
{
	if (is_selected_value(data->tokenizer_filename)) {
		append_arg_path(data->sd_cmd_array, "--tokenizer", TOKENIZER_PATH, data->tokenizer_filename);
	}
}

static void append_flow_shift(GenerationSnapshotData *data)
{
	if (data->flow_shift_value > 0.0) {
		append_arg(data->sd_cmd_array, "--flow-shift");
		g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.1f", data->flow_shift_value));
	}
}

static void append_adetailer_or_inpaint(GenerationSnapshotData *data)
{
	if (data->detector_enabled && is_selected_value(data->detector_filename)) {
		const char *pos_adapters = data->positive_adapters ? data->positive_adapters : "";
		const char *neg_adapters = data->negative_adapters ? data->negative_adapters : "";

		append_arg_path(data->sd_cmd_array, "--ad-model", DETECTOR_PATH, data->detector_filename);

		if (!is_string_blank(data->detector_positive_prompt)) {
			append_arg(data->sd_cmd_array, "--ad-prompt");
			g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%s%s", data->detector_positive_prompt, pos_adapters));
		}

		if (!is_string_blank(data->detector_negative_prompt)) {
			append_arg(data->sd_cmd_array, "--ad-negative-prompt");
			g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%s%s", data->detector_negative_prompt, neg_adapters));
		}

		char *confidence_str = ascii_format_double("%.2f", data->detector_confidence_value);
		char *denoise_str = ascii_format_double("%.2f", data->detector_denoise_value);

		append_arg(data->sd_cmd_array, "--extra-ad-args");
		g_ptr_array_add(
			data->sd_cmd_array,
			g_strdup_printf(
				"confidence=%s,"
				"denoising_strength=%s,"
				"inpaint_width=%d,"
				"inpaint_height=%d,"
				"inpaint_padding=%d,"
				"input_size=%d,"
				"mask_blur=%d",
				confidence_str,
				denoise_str,
				data->detector_inpaint_size_value,
				data->detector_inpaint_size_value,
				data->detector_inpaint_padding_value,
				data->detector_input_size_value,
				data->detector_mask_blur_value
			)
		);

		g_free(confidence_str);
		g_free(denoise_str);
	} else if (data->inpaint_enabled) {
		if (check_file_exists(MASK_IMG_PATH, 0) == 1) {
			append_arg_pair(data->sd_cmd_array, "--mask", MASK_IMG_PATH);
		} else {
			show_simple_message(data->win, "Could not find mask image.",
				"Please check that you’ve saved the mask image.", 1);
		}
	}
}

static void warn_adetailer_without_input_image(GenerationSnapshotData *data)
{
	if (!has_input_image(data) && data->detector_enabled) {
		show_simple_message(data->win, "ADetailer is enabled, but no base image is set.",
			"ADetailer will be skipped and a normal generation will be performed. If this is not what you intended, cancel the current generation.", 1);
	}
}

static void append_input_image_init(GenerationSnapshotData *data)
{
	warn_adetailer_without_input_image(data);

	if (has_input_image(data)) {
		append_arg_pair(data->sd_cmd_array, "--init-img", data->img2img_file_path);
		append_arg(data->sd_cmd_array, "--strength");
		g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.2f", data->denoise_strength_value));
		append_adetailer_or_inpaint(data);
	}
}

static void append_input_image_ref(GenerationSnapshotData *data, gboolean warn_if_missing, const char *family_name)
{
	if (is_adetailer_active(data, FALSE)) {
		append_arg_pair(data->sd_cmd_array, "--init-img", data->img2img_file_path);
		append_arg(data->sd_cmd_array, "--strength");
		g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.2f", data->denoise_strength_value));
		append_adetailer_or_inpaint(data);
		return;
	}

	warn_adetailer_without_input_image(data);

	if (has_input_image(data)) {
		append_arg_pair(data->sd_cmd_array, "--ref-image", data->img2img_file_path);
		if (data->inpaint_enabled) {
			if (check_file_exists(MASK_IMG_PATH, 0) == 1) {
				append_arg_pair(data->sd_cmd_array, "--mask", MASK_IMG_PATH);
			} else {
				show_simple_message(data->win, "Could not find mask image.",
					"Please check that you’ve saved the mask image.", 1);
			}
		}
	} else if (warn_if_missing) {
		g_warning("[W] %s requires --ref-image, but no input image is selected.\n", family_name);
	}
}

static void append_hires_and_upscaler(GenerationSnapshotData *data)
{
	if (data->hires_upscaler_index > 0 && (size_t)data->hires_upscaler_index < LIST_HIRES_UPSCALERS_COUNT - 1) {
		append_arg(data->sd_cmd_array, "--hires");
		append_arg_pair(data->sd_cmd_array, "--hires-upscaler", LIST_HIRES_UPSCALERS[data->hires_upscaler_index]);

		append_arg(data->sd_cmd_array, "--hires-scale");
		g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.2f", data->hires_scale_value));

		append_arg(data->sd_cmd_array, "--hires-steps");
		g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%d", data->hires_steps_value));

		append_arg(data->sd_cmd_array, "--hires-denoising-strength");
		g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.2f", data->hires_denoise_value));
	}

	if (is_selected_value(data->upscaler_filename)) {
		append_arg_path(data->sd_cmd_array, "--upscale-model", UPSCALES_PATH, data->upscaler_filename);
		append_arg(data->sd_cmd_array, "--upscale-repeats");
		g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%d", data->upscale_passes_value));
	}
}

static void append_common_generation_args(GenerationSnapshotData *data, gboolean include_clip_skip)
{
	if (data->mmap_enabled) {
		append_arg(data->sd_cmd_array, "--mmap");
	}

	append_arg(data->sd_cmd_array, "--cfg-scale");
	g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.1f", data->cfg_scale_value));

	if (include_clip_skip) {
		append_arg(data->sd_cmd_array, "--clip-skip");
		g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%d", data->clip_skip_value));
	}

	if (data->sampler_index >= 0 && (size_t)data->sampler_index < LIST_SAMPLES_COUNT - 1) {
		append_arg_pair(data->sd_cmd_array, "--sampling-method", LIST_SAMPLES[data->sampler_index]);
	}

	if (data->scheduler_index >= 0 && (size_t)data->scheduler_index < LIST_SCHEDULES_COUNT - 1) {
		append_arg_pair(data->sd_cmd_array, "--scheduler", LIST_SCHEDULES[data->scheduler_index]);
	}

	append_arg(data->sd_cmd_array, "--seed");
	g_ptr_array_add(data->sd_cmd_array, g_strdup_printf ("%" G_GINT64_FORMAT, data->seed_value >= -1 ? data->seed_value : (gint64) DEFAULT_SEED));

	append_arg(data->sd_cmd_array, "--steps");
	g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%d", data->step_count_value > 0 ? data->step_count_value : DEFAULT_N_STEPS));

	append_arg(data->sd_cmd_array, "--batch-count");
	g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%d", data->batch_count_value > 0 ? data->batch_count_value : DEFAULT_BATCH_COUNT));

	if (data->width_index >= 0 && (size_t)data->width_index < LIST_RESOLUTIONS_STR_COUNT - 1 &&
	    data->height_index >= 0 && (size_t)data->height_index < LIST_RESOLUTIONS_STR_COUNT - 1) {
		append_arg_pair(data->sd_cmd_array, "--width", LIST_RESOLUTIONS_STR[data->width_index]);
		append_arg_pair(data->sd_cmd_array, "--height", LIST_RESOLUTIONS_STR[data->height_index]);
	}

	if (data->vae_tiling_index > 0 && (size_t)data->vae_tiling_index < LIST_VAE_TILE_SIZES_COUNT - 1) {
		append_arg(data->sd_cmd_array, "--vae-tiling");
		append_arg_pair(data->sd_cmd_array, "--vae-tile-size", LIST_VAE_TILE_SIZES[data->vae_tiling_index]);
	}

	if (data->flash_attn_value == 2) {
		append_arg_pair(data->sd_cmd_array, "--flash-attn", "on");
	} else if (data->flash_attn_value == 1) {
		append_arg_pair(data->sd_cmd_array, "--flash-attn", "off,diffusion=on");
	} else if (data->flash_attn_value == 0) {
		append_arg_pair(data->sd_cmd_array, "--flash-attn", "auto");
	}
}

static void append_prompts(GenerationSnapshotData *data)
{
	const char *pos_adapters = data->positive_adapters ? data->positive_adapters : "";
	const char *neg_prompt = data->negative_prompt ? data->negative_prompt : "";
	const char *neg_adapters = data->negative_adapters ? data->negative_adapters : "";

	if (data->positive_prompt != NULL) {
		append_arg(data->sd_cmd_array, "--prompt");
		g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%s%s", data->positive_prompt, pos_adapters));
	}

	if (!is_string_blank(neg_prompt) || !is_string_blank(neg_adapters)) {
		append_arg(data->sd_cmd_array, "--negative-prompt");
		g_ptr_array_add(data->sd_cmd_array, g_strdup_printf("%s%s", neg_prompt, neg_adapters));
	}
}

static void append_backend_args(GenerationSnapshotData *data)
{
	char *runtime_backend_str = g_strdup_printf("diffusion=%s,te=%s,vae=%s,controlnet=%s,upscaler=%s,detector=%s",
		LIST_BACKENDS[sanitize_backend_selection(data->model_runtime_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->te_runtime_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->vae_runtime_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->cnet_runtime_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->upscaler_runtime_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->detector_runtime_backend_index)]);

	char *parameter_backend_str = g_strdup_printf("diffusion=%s,te=%s,vae=%s,controlnet=%s,upscaler=%s,detector=%s",
		LIST_BACKENDS[sanitize_backend_selection(data->model_param_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->te_param_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->vae_param_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->cnet_param_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->upscaler_param_backend_index)],
		LIST_BACKENDS[sanitize_backend_selection(data->detector_param_backend_index)]);

	append_arg(data->sd_cmd_array, "--backend");
	g_ptr_array_add(data->sd_cmd_array, runtime_backend_str);

	append_arg(data->sd_cmd_array, "--params-backend");
	g_ptr_array_add(data->sd_cmd_array, parameter_backend_str);
}

static void append_output_path(GenerationSnapshotData *data)
{
	char *output_str = NULL;
	char *out_timestamp = get_time_str();
	const char *batch_suf = (data->batch_count_value > 1) ? "_%02d" : "";

	if (!out_timestamp) {
		g_printerr("Failed to acquire timestamp. Using default value.\nTry restarting the app or deleting the '.cache' folder. If the issue persists, please report it.\n");
	}

	#ifdef G_OS_WIN32
		if (out_timestamp) {
			output_str = g_strdup_printf(".\\outputs\\IMG_%s%s.png", out_timestamp, batch_suf);
		} else {
			output_str = g_strdup_printf(".\\outputs\\IMG%s.png", batch_suf);
		}
	#else
		if (out_timestamp) {
			output_str = g_strdup_printf("%s/IMG_%s%s.png", OUTPUTS_PATH, out_timestamp, batch_suf);
		} else {
			output_str = g_strdup_printf("%s/IMG%s.png", OUTPUTS_PATH, batch_suf);
		}
	#endif

	if (out_timestamp) free(out_timestamp);

	g_clear_pointer(&data->output_path, g_free);
	data->output_path = get_unique_filepath(output_str);

	if (data->output_path != NULL) {
		append_arg_pair(data->sd_cmd_array, "--output", data->output_path);
	}
}

static void build_anima_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "Anima");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "Anima", NULL);
	append_text_encoder(data, "--llm", TRUE, "Anima");
	append_tokenizer(data);
	append_input_image_init(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_chroma_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "Chroma");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "Chroma", "not needed for pixel-space Chroma1-Radiance");
	append_text_encoder(data, "--t5xxl", TRUE, "Chroma");
	append_tokenizer(data);
	append_input_image_init(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);

	if (!data->chroma_dit_mask_enabled) {
		append_arg_pair(data->sd_cmd_array, "--model-args", "chroma_use_dit_mask=false");
	}

	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_flux1_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "FLUX.1");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "FLUX.1", NULL);
	append_clip_l(data, TRUE, "FLUX.1");
	append_text_encoder(data, "--t5xxl", TRUE, "FLUX.1");
	append_tokenizer(data);

	if (data->kontext_enabled) {
		append_input_image_ref(data, TRUE, "FLUX.1 Kontext");
	} else {
		append_input_image_init(data);
	}

	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_flux2_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "FLUX.2");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "FLUX.2", NULL);
	append_text_encoder(data, "--llm", TRUE, "FLUX.2");
	append_llm_vision(data, FALSE, "FLUX.2");
	append_tokenizer(data);
	append_input_image_ref(data, FALSE, "FLUX.2");
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_flux3_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "FLUX.3");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "FLUX.3", NULL);
	append_text_encoder(data, "--llm", TRUE, "FLUX.3");
	append_llm_vision(data, TRUE, "FLUX.3");
	append_tokenizer(data);
	append_input_image_ref(data, FALSE, "FLUX.3");
	append_flow_shift(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_krea2_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "Krea-2");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "Krea-2", NULL);
	append_text_encoder(data, "--llm", TRUE, "Krea-2");
	append_llm_vision(data, TRUE, "Krea-2");
	append_tokenizer(data);
	// TODO: add extra model option with (--ref-image-args "preset=krea2_ostris_edit").
	append_input_image_ref(data, FALSE, "Krea-2");
	append_flow_shift(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_moss_image_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "MOSS-Image");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "MOSS-Image", "FLUX.2 VAE");
	append_text_encoder(data, "--llm", TRUE, "MOSS-Image");
	// TODO: Test if llm-vision here is working with current sd.cpp commit.
	append_llm_vision(data, TRUE, "MOSS-Image");
	append_tokenizer(data);
	append_input_image_ref(data, TRUE, "MOSS-Image");
	append_flow_shift(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_qwen2_1_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "Qwen Image 2.1");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "Qwen Image 2.1", NULL);
	append_text_encoder(data, "--llm", TRUE, "Qwen Image 2.1");
	append_llm_vision(data, TRUE, "Qwen Image 2.1");
	append_tokenizer(data);
	append_input_image_ref(data, FALSE, "Qwen Image 2.1");
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	if (data->qwen_2_turbo_sigma_preset_enabled) {
		append_arg_pair(data->sd_cmd_array, "--sigmas", "qwen-image-2.1-turbo");
	}
	// TODO: add prefix cache settings for this.
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_qwen_image_edit_2511_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "Qwen Image Edit 2511");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "Qwen Image Edit 2511", NULL);
	append_text_encoder(data, "--llm", TRUE, "Qwen Image Edit 2511");
	append_llm_vision(data, FALSE, "Qwen Image Edit 2511");
	append_tokenizer(data);
	append_input_image_ref(data, TRUE, "Qwen Image Edit 2511");
	append_flow_shift(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_arg_pair(data->sd_cmd_array, "--model-args", "qwen_image_zero_cond_t=true");
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_sd_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, TRUE);
	append_base_model(data, "--model", "SD (1.X/2.X/XL)");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_arg_pair(data->sd_cmd_array, "--embd-dir", EMBEDDINGS_PATH);
	append_vae(data, FALSE, "SD (1.X/2.X/XL)", NULL);

	warn_adetailer_without_input_image(data);

	if (has_input_image(data)) {
		if (is_selected_value(data->cnet_filename)) {
			append_arg_path(data->sd_cmd_array, "--control-net", CONTROLNET_PATH, data->cnet_filename);
			append_arg_pair(data->sd_cmd_array, "--control-image", data->img2img_file_path);
			append_arg(data->sd_cmd_array, "--control-strength");
			g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.2f", data->cnet_strength_value));
		} else {
			append_arg_pair(data->sd_cmd_array, "--init-img", data->img2img_file_path);
			append_arg(data->sd_cmd_array, "--strength");
			g_ptr_array_add(data->sd_cmd_array, ascii_format_double("%.2f", data->denoise_strength_value));
			append_adetailer_or_inpaint(data);
		}
	}

	append_hires_and_upscaler(data);

	if (data->taesd_enabled) {
		char *taesd_path = g_strdup_printf("%s/taesd_decoder.safetensors", VAES_PATH);
		if (check_file_exists(taesd_path, 0) == 1) {
			append_arg_pair(data->sd_cmd_array, "--taesd", taesd_path);
		} else {
			g_printerr("Error loading file '%s'. The file must be located in this exact path and have the correct name.\n", taesd_path);
		}
		g_free(taesd_path);
	}

	append_common_generation_args(data, TRUE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_sd3_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--model", "SD 3.X");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, FALSE, "SD 3.X", NULL);

	gboolean has_any_separate_te = is_selected_value(data->clip_l_filename) ||
		is_selected_value(data->clip_g_filename) ||
		is_selected_value(data->text_enc_filename);

	append_clip_l(data, has_any_separate_te, "SD 3.X");
	append_clip_g(data, has_any_separate_te, "SD 3.X");
	append_text_encoder(data, "--t5xxl", has_any_separate_te, "SD 3.X");
	append_tokenizer(data);
	append_input_image_init(data);
	append_flow_shift(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

static void build_z_image_cmd(GenerationSnapshotData *data)
{
	append_executable_and_mode(data, FALSE);
	append_base_model(data, "--diffusion-model", "Z-Image");
	append_arg_pair(data->sd_cmd_array, "--lora-model-dir", LORAS_PATH);
	append_vae(data, TRUE, "Z-Image", "not needed for pixel-space Z-Image L2P");
	append_text_encoder(data, "--llm", TRUE, "Z-Image");
	append_tokenizer(data);
	append_input_image_init(data);
	append_hires_and_upscaler(data);
	append_common_generation_args(data, FALSE);
	// TODO: add the --type bf16 flag (pixel-space Z-Image L2P variant uses it).
	append_prompts(data);
	append_backend_args(data);
	append_output_path(data);
}

gboolean gen_sd_string(GenerationSnapshotData *data)
{
	if (data == NULL || data->sd_cmd_array == NULL) {
		g_printerr("[E] Invalid generation data passed to gen_sd_string.\n");
		return FALSE;
	}

	g_ptr_array_set_size(data->sd_cmd_array, 0);
	g_clear_pointer(&data->output_path, g_free);

	switch (data->checkpoint_family_index) {
		case MODEL_FAMILY_ANIMA:
			build_anima_cmd(data);
			break;
		case MODEL_FAMILY_CHROMA:
			build_chroma_cmd(data);
			break;
		case MODEL_FAMILY_FLUX1:
			build_flux1_cmd(data);
			break;
		case MODEL_FAMILY_FLUX2:
			build_flux2_cmd(data);
			break;
		case MODEL_FAMILY_FLUX3:
			build_flux3_cmd(data);
			break;
		case MODEL_FAMILY_KREA2:
			build_krea2_cmd(data);
			break;
		case MODEL_FAMILY_MOSS_IMAGE:
			build_moss_image_cmd(data);
			break;
		case MODEL_FAMILY_QWEN_IMAGE_2_1:
			build_qwen2_1_cmd(data);
			break;
		case MODEL_FAMILY_QWEN_IMAGE_EDIT_2511:
			build_qwen_image_edit_2511_cmd(data);
			break;
		case MODEL_FAMILY_SD:
			build_sd_cmd(data);
			break;
		case MODEL_FAMILY_SD3:
			build_sd3_cmd(data);
			break;
		case MODEL_FAMILY_Z_IMAGE:
			build_z_image_cmd(data);
			break;
		default:
			g_printerr("[WIP] Model family index %d is not implemented yet.\n", data->checkpoint_family_index);
			return FALSE;
	}

	if (data->sd_cmd_array->len == 0) {
		g_printerr("[WIP] Command builder produced no arguments for model family index %d.\n", data->checkpoint_family_index);
		return FALSE;
	}

	g_ptr_array_add(data->sd_cmd_array, NULL);

	if (data->update_cache_enabled) {
		update_cache(data);
	}

	if (data->app_data && data->app_data->verbose_bool == ENABLED_OPT && data->sd_cmd_array != NULL) {
		char *final_cmd = g_strjoinv(" ", (char **)data->sd_cmd_array->pdata);
		g_print("Executing: %s\n", final_cmd);
		g_free(final_cmd);
	}

	return TRUE;
}
