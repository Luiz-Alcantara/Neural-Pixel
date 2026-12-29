#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cmd_generator.h"
#include "constants.h"
#include "dgl_templates.h"
#include "file_utils.h"
#include "handle_cache.h"
#include "str_utils.h"
#include "widgets_cb.h"

static const char *TAESD_FILENAME = "taesd_decoder.safetensors";

typedef enum {
	REF_NONE = 0,
	REF_IMG2IMG = 1,
	REF_KONTEXT = 2,
	REF_FLUX_EDIT = 3,
	REF_KREA2_EDIT = 4,
	REF_QWEN21_EDIT = 5,
	REF_QWEN_EDIT = 6,
	REF_MOSS_INLINE = 7,
	REF_MOSS_EDIT_HQ = 8,
	REF_MOSS_EDIT_CHINOLL = 9
} DglRefMode;

typedef struct {
	char *path;
	double weight;
} DglLoraEntry;

typedef struct {
	const char *family_name;
	const char *dgl_family;
	const char *model_args;
	const char *wtype;
	gboolean use_family_from;
	gboolean use_unet_loader;
	gboolean allow_embeddings;
	gboolean allow_clip_skip;
	gboolean allow_controlnet;
	gboolean z_image_cnet;
	gboolean moss_skip_layer;
	gboolean use_qwen_turbo_sigmas;
	gboolean use_taesd;
	gboolean use_separate_clip_l;
	gboolean use_separate_clip_g;
	gboolean use_t5_path;
	gboolean te_uses_model_path;
	gboolean te_uses_clip_l_as_path;
	gboolean te_uses_vision;
	gboolean te_uses_tokenizer;
	gboolean apply_lora_to_text;
	gboolean require_lora;
	gboolean require_input_image;
	double default_flow_shift;
	DglRefMode ref_mode;
} DglFamilySpec;

typedef struct {
	const char *dir_path;
	GPtrArray *entries;
	gboolean loaded;
} AdapterDirCache;

static void adapter_dir_cache_clear(AdapterDirCache *cache)
{
	if (cache == NULL) return;
	g_clear_pointer(&cache->entries, g_ptr_array_unref);
	cache->loaded = FALSE;
}

static const GPtrArray *adapter_dir_cache_get(AdapterDirCache *cache)
{
	if (cache == NULL || cache->dir_path == NULL) return NULL;
	if (!cache->loaded) {
		cache->loaded = TRUE;
		GDir *dir = g_dir_open(cache->dir_path, 0, NULL);
		if (dir != NULL) {
			cache->entries = g_ptr_array_new_with_free_func(g_free);
			const char *entry;
			while ((entry = g_dir_read_name(dir)) != NULL) {
				g_ptr_array_add(cache->entries, g_strdup(entry));
			}
			g_dir_close(dir);
		}
	}
	return cache->entries;
}

static void dgl_lora_entry_free(gpointer ptr)
{
	DglLoraEntry *entry = ptr;
	if (entry == NULL) return;
	g_free(entry->path);
	g_free(entry);
}

static gboolean is_selected_value(const char *value)
{
	return value != NULL && value[0] != '\0' && strcmp(value, OPTIONAL_ITEMS) != 0;
}

static gboolean has_input_image(const GenerationSnapshotData *data)
{
	return is_selected_value(data->img2img_file_path);
}

static gboolean has_gguf_extension(const char *filename)
{
	if (filename == NULL) return FALSE;
	size_t len = strlen(filename);
	return len > 5 && g_ascii_strcasecmp(filename + len - 5, ".gguf") == 0;
}

static gboolean contains_ascii_icase(const char *haystack, const char *needle)
{
	if (haystack == NULL || needle == NULL) return FALSE;
	size_t needle_len = strlen(needle);
	if (needle_len == 0) return TRUE;
	for (const char *p = haystack; *p != '\0'; p++) {
		if (g_ascii_strncasecmp(p, needle, needle_len) == 0) return TRUE;
	}
	return FALSE;
}

static gboolean is_inpaint_checkpoint(const char *filename)
{
	if (filename == NULL) return FALSE;
	return contains_ascii_icase(filename, "inpaint") || contains_ascii_icase(filename, "fill");
}

static gboolean is_cfg_pp_sampler(const char *sampler)
{
	if (sampler == NULL) return FALSE;
	return strcmp(sampler, "euler_cfg_pp") == 0 || strcmp(sampler, "euler_a_cfg_pp") == 0;
}

static int sanitize_backend_selection(int selected_index)
{
	if (LIST_BACKENDS_COUNT > 1 && selected_index >= 0 && (size_t)selected_index < LIST_BACKENDS_COUNT - 1) return selected_index;
	g_warning("[W] Invalid backend index %d; falling back to default backend (index 0)", selected_index);
	return 0;
}

gint64 safe_seed_offset(gint64 base_seed, guint offset)
{
	if (base_seed < 0) base_seed = 0;
	if ((guint64)offset > (guint64)(G_MAXINT64 - base_seed)) {
		return (gint64)((guint64)offset - (guint64)(G_MAXINT64 - base_seed) - 1);
	}
	return base_seed + (gint64)offset;
}

static const char *get_explicit_backend(int selected_index)
{
	int idx = sanitize_backend_selection(selected_index);
	if (idx == 0) return NULL;
	return LIST_BACKENDS[idx];
}

static const char *get_attn_type(int flash_attn_value, gboolean is_diffusion)
{
	if (flash_attn_value == 2) return "flash";
	if (flash_attn_value == 1) return is_diffusion ? "flash" : "off";
	return NULL;
}

static const char *get_lora_apply_mode(int lora_apply_mode_value)
{
	if (lora_apply_mode_value == 2) return "forward";
	if (lora_apply_mode_value == 1) return "merge";
	return NULL;
}

static void append_json_string(GString *out, const char *str)
{
	if (out == NULL) return;
	g_string_append_c(out, '"');
	if (str != NULL) {
		const unsigned char *p = (const unsigned char *)str;
		while (*p != '\0') {
			const unsigned char *span = p;
			while (*p >= 0x20 && *p != '"' && *p != '\\') {
				p++;
			}
			if (p > span) {
				g_string_append_len(out, (const char *)span, (gssize)(p - span));
			}
			if (*p == '\0') break;

			switch (*p) {
				case '"':
					g_string_append(out, "\\\"");
					break;
				case '\\':
					g_string_append(out, "\\\\");
					break;
				case '\b':
					g_string_append(out, "\\b");
					break;
				case '\f':
					g_string_append(out, "\\f");
					break;
				case '\n':
					g_string_append(out, "\\n");
					break;
				case '\r':
					g_string_append(out, "\\r");
					break;
				case '\t':
					g_string_append(out, "\\t");
					break;
				default:
					g_string_append_printf(out, "\\u%04x", *p);
					break;
			}
			p++;
		}
	}
	g_string_append_c(out, '"');
}

static void append_var_string(GString *out, const char *name, const char *value)
{
	g_string_append_printf(out, "    %s = ", name);
	append_json_string(out, value);
	g_string_append_c(out, '\n');
}

static void append_var_double(GString *out, const char *name, const char *fmt, double value)
{
	char num[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(num, sizeof(num), fmt, value);
	g_string_append_printf(out, "    %s = %s\n", name, num);
}

static void append_var_lora_lists(GString *out, const GPtrArray *loras)
{
	if (loras == NULL || loras->len == 0) return;

	g_string_append(out, "    lora_paths = [");
	for (guint i = 0; i < loras->len; i++) {
		const DglLoraEntry *e = g_ptr_array_index(loras, i);
		if (i > 0) g_string_append(out, ", ");
		append_json_string(out, e->path);
	}
	g_string_append(out, "]\n");

	g_string_append(out, "    lora_strengths = [");
	for (guint i = 0; i < loras->len; i++) {
		const DglLoraEntry *e = g_ptr_array_index(loras, i);
		char w_str[G_ASCII_DTOSTR_BUF_SIZE];
		g_ascii_formatd(w_str, sizeof(w_str), "%.2f", e->weight);
		if (i > 0) g_string_append(out, ", ");
		g_string_append(out, w_str);
	}
	g_string_append(out, "]\n");
}

static char *resolve_adapter_file_path(AdapterDirCache *cache, const char *adapter_name)
{
	if (cache == NULL || cache->dir_path == NULL || adapter_name == NULL || adapter_name[0] == '\0') return NULL;

	char *direct = g_strdup_printf("%s/%s", cache->dir_path, adapter_name);
	if (g_file_test(direct, G_FILE_TEST_IS_REGULAR)) {
		return direct;
	}
	g_free(direct);

	const GPtrArray *entries = adapter_dir_cache_get(cache);
	if (entries == NULL) return NULL;

	size_t adapter_len = strlen(adapter_name);
	char *ci_match = NULL;
	for (guint i = 0; i < entries->len; i++) {
		const char *entry = g_ptr_array_index(entries, i);
		if (g_ascii_strncasecmp(entry, adapter_name, adapter_len) != 0) continue;
		if (entry[adapter_len] != '\0' && entry[adapter_len] != '.') continue;

		char *stripped = strip_model_extension(entry);
		if (stripped == NULL) continue;

		gboolean exact = (strcmp(stripped, adapter_name) == 0 || strcmp(entry, adapter_name) == 0);
		gboolean ci = (!exact && ci_match == NULL &&
			(g_ascii_strcasecmp(stripped, adapter_name) == 0 || g_ascii_strcasecmp(entry, adapter_name) == 0));
		g_free(stripped);

		if (!exact && !ci) continue;

		char *full = g_strdup_printf("%s/%s", cache->dir_path, entry);
		if (!g_file_test(full, G_FILE_TEST_IS_REGULAR)) {
			g_free(full);
			continue;
		}
		if (exact) {
			g_free(ci_match);
			return full;
		}
		ci_match = full;
	}

	return ci_match;
}

static gboolean lora_list_contains(const GPtrArray *loras, const char *path)
{
	if (loras == NULL) return FALSE;
	for (guint i = 0; i < loras->len; i++) {
		const DglLoraEntry *e = g_ptr_array_index(loras, i);
		if (g_strcmp0(e->path, path) == 0) return TRUE;
	}
	return FALSE;
}

static void collect_loras_from_text(GPtrArray *loras, const char *text, GtkWidget *win, AdapterDirCache *lora_cache)
{
	if (text == NULL || text[0] == '\0') return;

	const char *p = text;
	const char *tag;
	while ((tag = strstr(p, "<lora:")) != NULL) {
		const char *start = tag + 6;
		const char *end = strchr(start, '>');
		if (end == NULL) break;

		const char *colon = memchr(start, ':', (size_t)(end - start));
		const char *name_end = colon ? colon : end;
		char *name = g_strndup(start, (gsize)(name_end - start));
		g_strstrip(name);

		double weight = 1.0;
		if (colon != NULL) {
			char *num_end = NULL;
			double v = g_ascii_strtod(colon + 1, &num_end);
			if (num_end != colon + 1 && isfinite(v)) weight = v;
		}

		if (name[0] != '\0') {
			char *resolved = resolve_adapter_file_path(lora_cache, name);
			if (resolved != NULL) {
				if (!lora_list_contains(loras, resolved)) {
					DglLoraEntry *entry = g_new0(DglLoraEntry, 1);
					entry->path = resolved;
					entry->weight = weight;
					g_ptr_array_add(loras, entry);
				} else {
					g_free(resolved);
				}
			} else {
				g_warning("[W] LoRA '%s' was not found in '%s'.", name, LORAS_PATH);
				if (win != NULL) {
					char *msg = g_strdup_printf("LoRA: '%s' was not found.\nGeneration will proceed without it.", name);
					show_simple_message(win, "LoRA not found", msg, 1);
					g_free(msg);
				}
			}
		}

		g_free(name);
		p = end + 1;
	}
}

static char *strip_lora_and_format_embeddings(const char *text, gboolean allow_embeddings, AdapterDirCache *embed_cache)
{
	if (text == NULL || text[0] == '\0') return g_strdup("");

	GString *out = g_string_sized_new(strlen(text));
	const char *p = text;

	while (*p != '\0') {
		if (*p == '<' && strncmp(p, "<lora:", 6) == 0) {
			const char *end = strchr(p + 6, '>');
			if (end != NULL) {
				p = end + 1;
				continue;
			}
		} else if (*p == '(' && strncmp(p, "(embedding:", 11) == 0) {
			const char *start = p + 11;
			const char *end = strchr(start, ')');
			if (end != NULL) {
				if (allow_embeddings) {
					char *name = g_strndup(start, (gsize)(end - start));
					g_strstrip(name);
					if (name[0] != '\0') {
						char *resolved = resolve_adapter_file_path(embed_cache, name);
						if (resolved != NULL) {
							g_string_append_printf(out, "<embedding:%s>", resolved);
							g_free(resolved);
						} else {
							g_warning("[W] Embedding '%s' was not found in '%s'.", name, EMBEDDINGS_PATH);
						}
					}
					g_free(name);
				}
				p = end + 1;
				continue;
			}
		}

		const char *span = p++;
		while (*p != '\0' && *p != '<' && *p != '(') {
			p++;
		}
		g_string_append_len(out, span, (gssize)(p - span));
	}

	g_strstrip(out->str);
	out->len = strlen(out->str);
	return g_string_free(out, FALSE);
}

static char *build_dgl_prompt(const char *base_prompt, const char *clean_adapters, gboolean allow_embeddings, AdapterDirCache *embed_cache)
{
	char *clean_base = strip_lora_and_format_embeddings(base_prompt, allow_embeddings, embed_cache);
	if (clean_adapters == NULL || clean_adapters[0] == '\0') return clean_base;

	if (clean_base[0] == '\0') {
		g_free(clean_base);
		return g_strdup(clean_adapters);
	}

	char *res = g_strconcat(clean_base, ", ", clean_adapters, NULL);
	g_free(clean_base);
	return res;
}

static gboolean parse_vae_tile_size(int vae_tiling_index, int *tw_out, int *th_out)
{
	if (LIST_VAE_TILE_SIZES_COUNT <= 1 || vae_tiling_index <= 0 || (size_t)vae_tiling_index >= LIST_VAE_TILE_SIZES_COUNT - 1) return FALSE;

	int tw = 0;
	int th = 0;
	if (sscanf(LIST_VAE_TILE_SIZES[vae_tiling_index], "%dx%d", &tw, &th) == 2 && tw > 0 && th > 0) {
		*tw_out = tw;
		*th_out = th;
		return TRUE;
	}
	return FALSE;
}

static void append_tiling_arg(GString *out, gboolean has_tiling, int tw, int th)
{
	if (has_tiling) g_string_append_printf(out, ", tiling = tiling(tile_size_w = %d, tile_size_h = %d)", tw, th);
}

static void append_loader_common_opts(GString *out, const char *family, gboolean use_family_from, const char *wtype, const char *model_args, int runtime_backend_index, int param_backend_index, const char *attn_type)
{
	if (family != NULL && family[0] != '\0') {
		g_string_append_printf(out, ", family = \"%s\"", family);
	} else if (use_family_from) {
		g_string_append(out, ", family_from = model_path");
	}
	if (wtype != NULL && wtype[0] != '\0') {
		g_string_append_printf(out, ", wtype = \"%s\"", wtype);
	}
	if (model_args != NULL && model_args[0] != '\0') {
		g_string_append(out, ", model_args = ");
		append_json_string(out, model_args);
	}
	const char *backend = get_explicit_backend(runtime_backend_index);
	if (backend != NULL) {
		g_string_append_printf(out, ", backend = \"%s\"", backend);
	}
	const char *params_backend = get_explicit_backend(param_backend_index);
	if (params_backend != NULL) {
		g_string_append_printf(out, ", params_backend = \"%s\"", params_backend);
	}
	if (attn_type != NULL) {
		g_string_append_printf(out, ", attn_type = \"%s\"", attn_type);
	}
}

static gboolean build_family_spec(const GenerationSnapshotData *data, DglFamilySpec *spec, gboolean *is_adetailer_existing_out, gboolean *is_adetailer_generated_out, gboolean *is_controlnet_out, gboolean *is_inpaint_out)
{
	memset(spec, 0, sizeof(*spec));

	gboolean has_img = has_input_image(data);
	gboolean want_cnet = has_img && is_selected_value(data->cnet_filename);
	gboolean want_adetailer = data->detector_enabled && is_selected_value(data->detector_filename);
	gboolean want_inpaint = has_img && data->inpaint_enabled && !want_adetailer;

	switch (data->checkpoint_family_index) {
		case MODEL_FAMILY_ANIMA:
			spec->family_name = "Anima";
			spec->dgl_family = "anima";
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_CHROMA:
			spec->family_name = "Chroma";
			spec->dgl_family = is_selected_value(data->vae_filename) ? "chroma" : "chroma_radiance";
			spec->use_t5_path = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			if (!data->chroma_dit_mask_enabled) {
				spec->model_args = "chroma_use_dit_mask=false";
			}
			break;
		case MODEL_FAMILY_FLUX1:
			spec->family_name = "FLUX.1";
			spec->dgl_family = "flux";
			spec->use_separate_clip_l = TRUE;
			spec->use_t5_path = TRUE;
			spec->te_uses_clip_l_as_path = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_FLUX2:
			spec->family_name = "FLUX.2";
			spec->dgl_family = NULL;
			spec->use_family_from = TRUE;
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_FLUX3:
			spec->family_name = "FLUX.3";
			spec->dgl_family = "flux3_klein";
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_KREA2:
			spec->family_name = "Krea-2";
			spec->dgl_family = "krea2";
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_MOSS_IMAGE:
			spec->family_name = "MOSS-Image";
			spec->dgl_family = "moss_image";
			spec->moss_skip_layer = TRUE;
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_MOSS_IMAGE_EDIT_HQ:
			spec->family_name = "MOSS-Image-Edit-HQ LoRA";
			spec->dgl_family = "moss_image";
			spec->moss_skip_layer = TRUE;
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			spec->require_lora = TRUE;
			spec->require_input_image = TRUE;
			break;
		case MODEL_FAMILY_MOSS_IMAGE_EDIT_CHINOLL:
			spec->family_name = "MOSS-Image-Edit chinoll LoRA";
			spec->dgl_family = "moss_image";
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			spec->require_lora = TRUE;
			spec->require_input_image = TRUE;
			break;
		case MODEL_FAMILY_QWEN_IMAGE_2_1:
			spec->family_name = "Qwen Image 2.1";
			spec->dgl_family = "qwen_image_2_1";
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			spec->use_qwen_turbo_sigmas = data->qwen_2_turbo_sigma_preset_enabled;
			break;
		case MODEL_FAMILY_QWEN_IMAGE_EDIT_2511:
			spec->family_name = "Qwen Image Edit 2511";
			spec->dgl_family = "qwen_image";
			if (data->qwen_zero_cond_t_enabled || has_img) {
				spec->model_args = "qwen_image_zero_cond_t=true";
			}
			spec->te_uses_vision = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			spec->default_flow_shift = 3.0;
			break;
		case MODEL_FAMILY_SD:
			spec->family_name = "SD (1.X/2.X/XL)";
			spec->dgl_family = NULL;
			spec->use_family_from = TRUE;
			spec->use_unet_loader = TRUE;
			spec->allow_embeddings = TRUE;
			spec->allow_clip_skip = TRUE;
			spec->allow_controlnet = TRUE;
			spec->te_uses_model_path = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_SD3:
			spec->family_name = "SD 3.X";
			spec->dgl_family = "sd3";
			spec->te_uses_model_path = TRUE;
			spec->use_separate_clip_l = TRUE;
			spec->use_separate_clip_g = TRUE;
			spec->use_t5_path = TRUE;
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		case MODEL_FAMILY_Z_IMAGE:
			spec->family_name = "Z-Image";
			if (is_selected_value(data->vae_filename)) {
				spec->dgl_family = "z_image";
				spec->allow_controlnet = TRUE;
				spec->z_image_cnet = TRUE;
			} else {
				spec->dgl_family = "z_image_l2p";
				spec->wtype = "bf16";
			}
			spec->te_uses_tokenizer = TRUE;
			spec->apply_lora_to_text = TRUE;
			break;
		default:
			g_printerr("[WIP] Model family index %d is not implemented yet.\n", data->checkpoint_family_index);
			return FALSE;
	}

	if (spec->require_input_image && !has_img) {
		g_warning("[W] %s requires an input image, but none is selected.", spec->family_name);
		if (data->win != NULL) {
			char *msg = g_strdup_printf("%s requires an input image.\nSelect an image in the Img2Img panel to proceed.", spec->family_name);
			show_simple_message(data->win, "No input image selected", msg, 1);
			g_free(msg);
		}
		return FALSE;
	}

	gboolean is_controlnet = want_cnet && spec->allow_controlnet;
	gboolean is_adetailer_existing = want_adetailer && has_img && !is_controlnet;
	gboolean is_adetailer_generated = want_adetailer && !is_adetailer_existing;
	gboolean is_inpaint = want_inpaint && !is_controlnet;

	if (data->detector_enabled && !is_selected_value(data->detector_filename)) {
		if (data->win != NULL) {
			show_simple_message(data->win, "No detector model selected.",
				"ADetailer is enabled, but no detector model is selected.\nADetailer will be skipped.", 1);
		}
	}

	if (is_inpaint && check_file_exists(MASK_IMG_PATH, 0) != 1) {
		if (data->win != NULL) {
			show_simple_message(data->win, "Could not find mask image.",
				"Please check that you’ve saved the mask image.", 1);
		}
		is_inpaint = FALSE;
	}

	if (spec->use_unet_loader && data->taesd_enabled) {
		char *taesd_path = g_strdup_printf("%s/%s", VAES_PATH, TAESD_FILENAME);
		if (check_file_exists(taesd_path, 0) == 1) {
			spec->use_taesd = TRUE;
		} else {
			g_printerr("Error loading file '%s'. The file must be located in this exact path and have the correct name.\n", taesd_path);
		}
		g_free(taesd_path);
	}

	if (has_img && !is_controlnet && !is_adetailer_existing && !is_inpaint) {
		switch (data->checkpoint_family_index) {
			case MODEL_FAMILY_FLUX1:
				spec->ref_mode = data->kontext_enabled ? REF_KONTEXT : REF_IMG2IMG;
				break;
			case MODEL_FAMILY_FLUX2:
			case MODEL_FAMILY_FLUX3:
				spec->ref_mode = REF_FLUX_EDIT;
				break;
			case MODEL_FAMILY_KREA2:
				spec->ref_mode = REF_KREA2_EDIT;
				break;
			case MODEL_FAMILY_MOSS_IMAGE:
				spec->ref_mode = REF_MOSS_INLINE;
				break;
			case MODEL_FAMILY_MOSS_IMAGE_EDIT_HQ:
				spec->ref_mode = REF_MOSS_EDIT_HQ;
				break;
			case MODEL_FAMILY_MOSS_IMAGE_EDIT_CHINOLL:
				spec->ref_mode = REF_MOSS_EDIT_CHINOLL;
				break;
			case MODEL_FAMILY_QWEN_IMAGE_2_1:
				spec->ref_mode = REF_QWEN21_EDIT;
				break;
			case MODEL_FAMILY_QWEN_IMAGE_EDIT_2511:
				spec->ref_mode = REF_QWEN_EDIT;
				break;
			default:
				spec->ref_mode = REF_IMG2IMG;
				break;
		}
	}

	if (!is_selected_value(data->checkpoint_filename)) {
		g_warning("[W] %s requires a base model, but none is selected.", spec->family_name);
	}
	if (!spec->te_uses_model_path && !spec->te_uses_clip_l_as_path && !is_selected_value(data->text_enc_filename)) {
		g_warning("[W] %s requires a text encoder, but none is selected.", spec->family_name);
	}
	if (spec->te_uses_clip_l_as_path) {
		if (!is_selected_value(data->clip_l_filename)) {
			g_warning("[W] %s requires CLIP-L, but none is selected.", spec->family_name);
		}
		if (!is_selected_value(data->text_enc_filename)) {
			g_warning("[W] %s requires T5-XXL, but none is selected.", spec->family_name);
		}
	}
	if (spec->te_uses_vision && !is_selected_value(data->llm_vision_filename) && has_img && has_gguf_extension(data->text_enc_filename)) {
		g_warning("[W] %s image editing with a GGUF text encoder may require an LLM vision projector, but none is selected.", spec->family_name);
	}

	*is_adetailer_existing_out = is_adetailer_existing;
	*is_adetailer_generated_out = is_adetailer_generated;
	*is_controlnet_out = is_controlnet;
	*is_inpaint_out = is_inpaint;
	return TRUE;
}

static gboolean prepare_output_paths(GenerationSnapshotData *data, int batch_count)
{
	char *out_timestamp = get_time_str();
	if (!out_timestamp) {
		g_printerr("Failed to acquire timestamp. Using default value.\nTry restarting the app or deleting the '.cache' folder. If the issue persists, please report it.\n");
	}

	g_clear_pointer(&data->output_path, g_free);
	if (data->saved_images == NULL) {
		data->saved_images = g_ptr_array_new_with_free_func(g_free);
	} else {
		g_ptr_array_set_size(data->saved_images, 0);
	}

	if (batch_count <= 1) {
		char *output_str = NULL;
		#ifdef G_OS_WIN32
			output_str = out_timestamp
				? g_strdup_printf(".\\outputs\\IMG_%s.png", out_timestamp)
				: g_strdup(".\\outputs\\IMG.png");
		#else
			output_str = out_timestamp
				? g_strdup_printf("%s/IMG_%s.png", OUTPUTS_PATH, out_timestamp)
				: g_strdup_printf("%s/IMG.png", OUTPUTS_PATH);
		#endif
		data->output_path = get_unique_filepath(output_str);
		if (data->saved_images != NULL && data->output_path != NULL) {
			g_ptr_array_add(data->saved_images, g_strdup(data->output_path));
		}
	} else {
		char *base_prefix = NULL;
		#ifdef G_OS_WIN32
			base_prefix = out_timestamp
				? g_strdup_printf(".\\outputs\\IMG_%s", out_timestamp)
				: g_strdup(".\\outputs\\IMG");
		#else
			base_prefix = out_timestamp
				? g_strdup_printf("%s/IMG_%s", OUTPUTS_PATH, out_timestamp)
				: g_strdup_printf("%s/IMG", OUTPUTS_PATH);
		#endif

		char *first_check = g_strdup_printf("%s_00.png", base_prefix);
		if (g_file_test(first_check, G_FILE_TEST_EXISTS)) {
			for (int suffix = 2; ; suffix++) {
				char *cand_prefix = g_strdup_printf("%s_%d", base_prefix, suffix);
				char *cand_first = g_strdup_printf("%s_00.png", cand_prefix);
				if (!g_file_test(cand_first, G_FILE_TEST_EXISTS)) {
					g_free(base_prefix);
					base_prefix = cand_prefix;
					g_free(cand_first);
					break;
				}
				g_free(cand_first);
				g_free(cand_prefix);
				if (suffix == G_MAXINT) break;
			}
		}
		g_free(first_check);

		data->output_path = g_strdup_printf("%s_%%02d.png", base_prefix);
		for (int i = 0; i < batch_count; i++) {
			if (data->saved_images != NULL) {
				g_ptr_array_add(data->saved_images, g_strdup_printf("%s_%02d.png", base_prefix, i));
			}
		}
		g_free(base_prefix);
	}

	if (out_timestamp) free(out_timestamp);
	return data->output_path != NULL;
}

static void append_sigmas_expr(GString *out, const char *var_name, const char *predict_name, const char *latent_name, const char *steps_name, const DglFamilySpec *spec, gboolean has_flow_shift)
{
	if (spec->use_qwen_turbo_sigmas) {
		g_string_append_printf(out, "    %s = %s\n", var_name, DGL_QWEN_TURBO_SIGMAS);
	} else if (has_flow_shift) {
		g_string_append_printf(out, "    %s = make_sigmas(%s, latent = %s, steps = %s, scheduler = scheduler, flow_shift = flow_shift)\n",
			var_name, predict_name, latent_name, steps_name);
	} else {
		g_string_append_printf(out, "    %s = make_sigmas(%s, latent = %s, steps = %s, scheduler = scheduler)\n",
			var_name, predict_name, latent_name, steps_name);
	}
}

static void append_adetailer_functions(GString *out, const DglFamilySpec *spec, gboolean has_flow_shift, gboolean has_tiling, int tw, int th)
{
	g_string_append(out, "fn inpaint_patch(image, mask, vae, ad_predict, rng_type, seed");
	if (!spec->use_qwen_turbo_sigmas) g_string_append(out, ", steps, scheduler");
	g_string_append(out, ", method, ad_strength");
	if (has_flow_shift) g_string_append(out, ", flow_shift");
	g_string_append(out, ") {\n");
	g_string_append(out, "    pixels = image::to_f32(image, channels = 3)\n");
	g_string_append(out, "    encode_rng = make_rng(rng_type, seed = seed)\n");
	g_string_append(out, "    base = vae_to_dit_latents(vae, vae_encode(vae, pixels, rng = encode_rng");
	append_tiling_arg(out, has_tiling, tw, th);
	g_string_append(out, "))\n");
	g_string_append(out, "    latent_region = latent_mask(mask, like = base)\n");
	g_string_append(out, "    rng = make_rng(rng_type, seed = seed)\n");
	append_sigmas_expr(out, "full_sigmas", "ad_predict", "base", "steps", spec, has_flow_shift);
	g_string_append(out, "    sigmas = slice_sigmas_by_strength(full_sigmas, ad_strength)\n");
	g_string_append(out, "    start = add_noise(ad_predict, base, tensor::randn_like(base, rng = rng), sigma = sigmas[0])\n");
	g_string_append(out, "    denoise_mask = tensor::max_pool2d(latent_region, kernel = [3, 3], padding_before = [1, 1])\n");
	g_string_append(out, "    latent = sample(start, sigmas, predict = ad_predict, method = method, base = base, denoise_mask = denoise_mask, rng = rng)\n");
	g_string_append(out, "    return vae_decode(vae, dit_to_vae_latents(vae, latent)");
	append_tiling_arg(out, has_tiling, tw, th);
	g_string_append(out, ")\n");
	g_string_append(out, "}\n\n");

	g_string_append(out, "fn refine_region(canvas, region, vae, ad_predict, rng_type, seed");
	if (!spec->use_qwen_turbo_sigmas) g_string_append(out, ", steps, scheduler");
	g_string_append(out, ", method, ad_size, ad_strength, ad_mask_blur");
	if (has_flow_shift) g_string_append(out, ", flow_shift");
	g_string_append(out, ") {\n");
	g_string_append(out, "    origin = region.box[:2]\n");
	g_string_append(out, "    extent = region.box[2:4]\n");
	g_string_append(out, "    channels = tensor::shape(canvas)[0]\n");
	g_string_append(out, "    last = channels - 1\n");
	g_string_append(out, "    rgb = tensor::index_select(canvas, axis = 0, indices = [0, math::min(1, last), math::min(2, last)])\n");
	g_string_append(out, "    image_crop = tensor::crop(rgb, axes = [1, 2], start = origin, size = extent)\n");
	g_string_append(out, "    mask_crop = tensor::crop(region.mask, axes = [1, 2], start = origin, size = extent)\n");
	g_string_append(out, "    image = tensor::interpolate(image_crop, size = ad_size, axes = [1, 2], mode = \"bilinear\")\n");
	g_string_append(out, "    mask = tensor::interpolate(mask_crop, size = ad_size, axes = [1, 2], mode = \"nearest_exact\")\n");
	g_string_append(out, "    region_seed = seed + region.index\n");
	g_string_append(out, "    patch = inpaint_patch(image, mask, vae, ad_predict, rng_type, region_seed");
	if (!spec->use_qwen_turbo_sigmas) g_string_append(out, ", steps, scheduler");
	g_string_append(out, ", method, ad_strength");
	if (has_flow_shift) g_string_append(out, ", flow_shift");
	g_string_append(out, ")\n");
	g_string_append(out, "    radius = math::ceil(ad_mask_blur * 2.5)\n");
	g_string_append(out, "    feather = tensor::gaussian_blur(region.mask, sigma = ad_mask_blur, radius = radius, axes = [1, 2])\n");
	g_string_append(out, "    refined = paste_region(rgb, patch, feather, origin, extent)\n");
	g_string_append(out, "    alpha = canvas[math::min(3, channels):]\n");
	g_string_append(out, "    return tensor::concat([refined, alpha], axis = 0)\n");
	g_string_append(out, "}\n\n");
}

static void append_predictor_args(GString *out, gboolean use_inpaint_concat, gboolean use_ref_latents, const char *ref_index_mode, const char *ref_rope_anchor, gboolean force_ref_timestep_zero)
{
	if (use_inpaint_concat) g_string_append(out, ", concat = concat_cond");
	if (use_ref_latents) {
		g_string_append(out, ", ref_latents = [reference_latent_0]");
		if (ref_index_mode != NULL) g_string_append_printf(out, ", ref_index_mode = \"%s\"", ref_index_mode);
		if (ref_rope_anchor != NULL) g_string_append_printf(out, ", ref_rope_anchor = \"%s\"", ref_rope_anchor);
		if (force_ref_timestep_zero) g_string_append(out, ", force_ref_timestep_zero = true");
	}
}

static char *build_model_cache_key(
	const GenerationSnapshotData *data,
	const DglFamilySpec *spec,
	const char *model_full_path,
	const char *vae_full_path,
	const char *text_full_path,
	const char *clip_l_full_path,
	const char *clip_g_full_path,
	const char *vision_full_path,
	const char *tokenizer_full_path,
	const char *cnet_full_path,
	const char *detector_full_path,
	const GPtrArray *loras)
{
	GString *key = g_string_sized_new(256);
	g_string_append_printf(key,
		"%d|%s|%s|%s|%d|%s|%s|%s|%s|%s|%s|%s|%s|%s|%d|%d,%d,%d,%d,%d,%d",
		data->checkpoint_family_index,
		spec->dgl_family ? spec->dgl_family : "",
		spec->model_args ? spec->model_args : "",
		spec->wtype ? spec->wtype : "",
		spec->use_taesd ? 1 : 0,
		model_full_path ? model_full_path : "",
		vae_full_path ? vae_full_path : "",
		text_full_path ? text_full_path : "",
		clip_l_full_path ? clip_l_full_path : "",
		clip_g_full_path ? clip_g_full_path : "",
		vision_full_path ? vision_full_path : "",
		tokenizer_full_path ? tokenizer_full_path : "",
		cnet_full_path ? cnet_full_path : "",
		detector_full_path ? detector_full_path : "",
		data->flash_attn_value,
		data->model_runtime_backend_index,
		data->model_param_backend_index,
		data->te_runtime_backend_index,
		data->te_param_backend_index,
		data->vae_runtime_backend_index,
		data->vae_param_backend_index);

	if (cnet_full_path != NULL) {
		g_string_append_printf(key, "|cnet_b:%d,%d",
			data->cnet_runtime_backend_index, data->cnet_param_backend_index);
	}
	if (detector_full_path != NULL) {
		g_string_append_printf(key, "|det_b:%d,%d",
			data->detector_runtime_backend_index, data->detector_param_backend_index);
	}

	if (loras != NULL) {
		for (guint i = 0; i < loras->len; i++) {
			const DglLoraEntry *e = g_ptr_array_index(loras, i);
			char w_str[G_ASCII_DTOSTR_BUF_SIZE];
			g_ascii_formatd(w_str, sizeof(w_str), "%.2f", e->weight);
			g_string_append_printf(key, "|lora:%s=%s", e->path ? e->path : "", w_str);
		}
	}

	return g_string_free(key, FALSE);
}

static char *build_gen_dgl_source(GenerationSnapshotData *data, char **cache_key_out)
{
	DglFamilySpec spec;
	gboolean is_adetailer_existing = FALSE;
	gboolean is_adetailer_generated = FALSE;
	gboolean is_controlnet = FALSE;
	gboolean is_inpaint = FALSE;

	if (!build_family_spec(data, &spec, &is_adetailer_existing, &is_adetailer_generated, &is_controlnet, &is_inpaint)) {
		return NULL;
	}

	gboolean has_adetailer = is_adetailer_existing || is_adetailer_generated;
	AdapterDirCache lora_cache = { .dir_path = LORAS_PATH };
	AdapterDirCache embed_cache = { .dir_path = EMBEDDINGS_PATH };

	GPtrArray *loras = g_ptr_array_new_with_free_func(dgl_lora_entry_free);
	collect_loras_from_text(loras, data->positive_adapters, data->win, &lora_cache);
	collect_loras_from_text(loras, data->positive_prompt, data->win, &lora_cache);
	if (has_adetailer) {
		collect_loras_from_text(loras, data->detector_positive_prompt, data->win, &lora_cache);
	}
	adapter_dir_cache_clear(&lora_cache);

	if (spec.require_lora && loras->len == 0) {
		g_warning("[W] %s requires a LoRA, but none is selected.", spec.family_name);
		if (data->win != NULL) {
			char *msg = g_strdup_printf("%s requires a LoRA to be loaded.\nSelect a compatible LoRA to proceed.", spec.family_name);
			show_simple_message(data->win, "No LoRA selected", msg, 1);
			g_free(msg);
		}
		g_ptr_array_unref(loras);
		return NULL;
	}

	int batch_count = data->batch_count_value > 0 ? data->batch_count_value : DEFAULT_BATCH_COUNT;
	if (!prepare_output_paths(data, batch_count)) {
		g_printerr("[E] Failed to prepare output path(s).\n");
		g_ptr_array_unref(loras);
		return NULL;
	}

	int width = 512;
	int height = 512;
	if (LIST_RESOLUTIONS_STR_COUNT > 1 && data->width_index >= 0 && (size_t)data->width_index < LIST_RESOLUTIONS_STR_COUNT - 1) {
		width = (int)g_ascii_strtoll(LIST_RESOLUTIONS_STR[data->width_index], NULL, 10);
	}
	if (LIST_RESOLUTIONS_STR_COUNT > 1 && data->height_index >= 0 && (size_t)data->height_index < LIST_RESOLUTIONS_STR_COUNT - 1) {
		height = (int)g_ascii_strtoll(LIST_RESOLUTIONS_STR[data->height_index], NULL, 10);
	}

	int steps = data->step_count_value > 0 ? data->step_count_value : DEFAULT_N_STEPS;
	const char *sampler = (LIST_SAMPLES_COUNT > 1 && data->sampler_index >= 0 && (size_t)data->sampler_index < LIST_SAMPLES_COUNT - 1)
		? LIST_SAMPLES[data->sampler_index]
		: LIST_SAMPLES[DEFAULT_SAMPLER];
	const char *scheduler = (LIST_SCHEDULES_COUNT > 1 && data->scheduler_index >= 0 && (size_t)data->scheduler_index < LIST_SCHEDULES_COUNT - 1)
		? LIST_SCHEDULES[data->scheduler_index]
		: LIST_SCHEDULES[DEFAULT_SCHEDULER];

	double cfg_scale = (isfinite(data->cfg_scale_value) && data->cfg_scale_value > 0.0) ? data->cfg_scale_value : DEFAULT_CFG;
	gboolean use_cfg = (cfg_scale > 1.0) || is_cfg_pp_sampler(sampler);

	double flow_shift = (isfinite(data->flow_shift_value) && data->flow_shift_value > 0.0) ? data->flow_shift_value : spec.default_flow_shift;
	gboolean has_flow_shift = (flow_shift > 0.0) && !spec.use_qwen_turbo_sigmas;

	gboolean has_clip_skip = spec.allow_clip_skip && data->clip_skip_value > 0;
	int tile_w = 0;
	int tile_h = 0;
	gboolean has_tiling = parse_vae_tile_size(data->vae_tiling_index, &tile_w, &tile_h);

	gboolean has_hires = !is_adetailer_existing &&
		LIST_HIRES_UPSCALERS_COUNT > 1 &&
		data->hires_upscaler_index > 0 &&
		(size_t)data->hires_upscaler_index < LIST_HIRES_UPSCALERS_COUNT - 1;
	int hires_width = width;
	int hires_height = height;
	int hires_steps = data->hires_steps_value > 0 ? data->hires_steps_value : DEFAULT_HIRES_STEPS;
	if (has_hires) {
		double scale = (isfinite(data->hires_scale_value) && data->hires_scale_value >= 1.0 && data->hires_scale_value <= 16.0)
			? data->hires_scale_value : DEFAULT_HIRES_SCALE;
		hires_width = ((int)((double)width * scale + 0.5) + 16) / 32 * 32;
		hires_height = ((int)((double)height * scale + 0.5) + 16) / 32 * 32;
		if (hires_width < 64) hires_width = 64;
		if (hires_height < 64) hires_height = 64;
	}

	gboolean use_inpaint_concat = is_inpaint && is_inpaint_checkpoint(data->checkpoint_filename);

	char *clean_pos_adapters = strip_lora_and_format_embeddings(data->positive_adapters, spec.allow_embeddings, &embed_cache);
	char *clean_neg_adapters = strip_lora_and_format_embeddings(data->negative_adapters, spec.allow_embeddings, &embed_cache);
	char *dgl_pos_prompt = build_dgl_prompt(data->positive_prompt, clean_pos_adapters, spec.allow_embeddings, &embed_cache);
	char *dgl_neg_prompt = build_dgl_prompt(data->negative_prompt, clean_neg_adapters, spec.allow_embeddings, &embed_cache);

	char *dgl_detail_pos = NULL;
	char *dgl_detail_neg = NULL;
	if (has_adetailer) {
		if (!is_string_blank(data->detector_positive_prompt)) {
			dgl_detail_pos = build_dgl_prompt(data->detector_positive_prompt, clean_pos_adapters, spec.allow_embeddings, &embed_cache);
		} else {
			dgl_detail_pos = g_strdup(dgl_pos_prompt);
		}

		if (!is_string_blank(data->detector_negative_prompt)) {
			dgl_detail_neg = build_dgl_prompt(data->detector_negative_prompt, clean_neg_adapters, spec.allow_embeddings, &embed_cache);
		} else {
			dgl_detail_neg = g_strdup(dgl_neg_prompt);
		}
	}
	g_free(clean_pos_adapters);
	g_free(clean_neg_adapters);
	adapter_dir_cache_clear(&embed_cache);

	if (spec.ref_mode == REF_MOSS_INLINE && strstr(dgl_pos_prompt, "<image:") == NULL) {
		char *with_img = dgl_pos_prompt[0] != '\0'
			? g_strdup_printf("<image:subject> %s", dgl_pos_prompt)
			: g_strdup("<image:subject>");
		g_free(dgl_pos_prompt);
		dgl_pos_prompt = with_img;
	}

	gboolean is_moss_edit = (spec.ref_mode == REF_MOSS_EDIT_HQ || spec.ref_mode == REF_MOSS_EDIT_CHINOLL);
	gboolean need_fit_ref = (spec.ref_mode == REF_KONTEXT || spec.ref_mode == REF_FLUX_EDIT ||
		spec.ref_mode == REF_KREA2_EDIT || spec.ref_mode == REF_QWEN21_EDIT || spec.ref_mode == REF_QWEN_EDIT);
	gboolean need_fit_canvas = (spec.ref_mode == REF_IMG2IMG || is_inpaint || is_controlnet);
	gboolean need_latent_mask = (is_inpaint || has_adetailer);
	gboolean need_slice_sigmas = (spec.ref_mode == REF_IMG2IMG || is_inpaint || has_hires || has_adetailer);

	char *model_full_path = is_selected_value(data->checkpoint_filename)
		? g_strdup_printf("%s/%s", CHECKPOINTS_PATH, data->checkpoint_filename)
		: g_strdup("");
	char *vae_full_path = NULL;
	if (spec.use_taesd) {
		vae_full_path = g_strdup_printf("%s/%s", VAES_PATH, TAESD_FILENAME);
	} else if (is_selected_value(data->vae_filename)) {
		vae_full_path = g_strdup_printf("%s/%s", VAES_PATH, data->vae_filename);
	}
	char *text_full_path = is_selected_value(data->text_enc_filename)
		? g_strdup_printf("%s/%s", TEXT_ENCODERS_PATH, data->text_enc_filename)
		: NULL;
	char *clip_l_full_path = (spec.use_separate_clip_l && is_selected_value(data->clip_l_filename))
		? g_strdup_printf("%s/%s", CLIPS_PATH, data->clip_l_filename)
		: NULL;
	char *clip_g_full_path = (spec.use_separate_clip_g && is_selected_value(data->clip_g_filename))
		? g_strdup_printf("%s/%s", CLIPS_PATH, data->clip_g_filename)
		: NULL;
	char *vision_full_path = (spec.te_uses_vision && is_selected_value(data->llm_vision_filename))
		? g_strdup_printf("%s/%s", LLM_VISION_PATH, data->llm_vision_filename)
		: NULL;
	char *tokenizer_full_path = (spec.te_uses_tokenizer && is_selected_value(data->tokenizer_filename))
		? g_strdup_printf("%s/%s", TOKENIZER_PATH, data->tokenizer_filename)
		: NULL;
	char *cnet_full_path = is_controlnet
		? g_strdup_printf("%s/%s", CONTROLNET_PATH, data->cnet_filename)
		: NULL;
	char *detector_full_path = has_adetailer
		? g_strdup_printf("%s/%s", DETECTOR_PATH, data->detector_filename)
		: NULL;

	GString *script = g_string_sized_new(4096);
	g_string_append(script, DGL_VERSION_HEADER);
	g_string_append(script, "\nvar {\n");
	append_var_string(script, "model_path", model_full_path);
	if (vae_full_path != NULL) append_var_string(script, "vae_path", vae_full_path);
	if (text_full_path != NULL) append_var_string(script, "text_path", text_full_path);
	if (clip_l_full_path != NULL) append_var_string(script, "clip_l_path", clip_l_full_path);
	if (clip_g_full_path != NULL) append_var_string(script, "clip_g_path", clip_g_full_path);
	if (vision_full_path != NULL) append_var_string(script, "vision_path", vision_full_path);
	if (tokenizer_full_path != NULL) append_var_string(script, "tokenizer_path", tokenizer_full_path);
	if (cnet_full_path != NULL) append_var_string(script, "cnet_path", cnet_full_path);
	if (detector_full_path != NULL) append_var_string(script, "detector_path", detector_full_path);
	if (has_input_image(data) && (spec.ref_mode != REF_NONE || is_controlnet || is_inpaint || is_adetailer_existing)) {
		append_var_string(script, "input_path", data->img2img_file_path);
	}
	if (is_inpaint) append_var_string(script, "mask_path", MASK_IMG_PATH);

	append_var_lora_lists(script, loras);

	if (!is_adetailer_existing) {
		append_var_string(script, "prompt", dgl_pos_prompt);
		if (use_cfg) {
			append_var_string(script, "negative_prompt", dgl_neg_prompt);
		}
	}
	if (has_adetailer) {
		append_var_string(script, "detail_prompt", dgl_detail_pos);
		if (use_cfg) {
			append_var_string(script, "detail_negative_prompt", dgl_detail_neg);
		}
	}

	gint64 base_seed = data->seed_value >= 0 ? data->seed_value : 0;
	gboolean need_base_seed_var = !is_adetailer_existing &&
		((is_controlnet && spec.z_image_cnet) || is_inpaint || spec.ref_mode == REF_IMG2IMG || need_fit_ref || is_moss_edit);
	if (need_base_seed_var) {
		g_string_append_printf(script, "    base_seed = %" G_GINT64_FORMAT "\n", base_seed);
	}
	append_var_string(script, "rng_type", "cuda");
	if (!is_adetailer_existing) {
		g_string_append_printf(script, "    width = %d\n", width);
		g_string_append_printf(script, "    height = %d\n", height);
	}
	if (!spec.use_qwen_turbo_sigmas) {
		g_string_append_printf(script, "    steps = %d\n", steps);
	}
	if (use_cfg) {
		append_var_double(script, "cfg_scale", "%.1f", cfg_scale);
	}
	append_var_string(script, "method", sampler);
	if (!spec.use_qwen_turbo_sigmas) {
		append_var_string(script, "scheduler", scheduler);
	}
	if (spec.ref_mode == REF_IMG2IMG || is_inpaint) {
		double denoise = isfinite(data->denoise_strength_value) ? data->denoise_strength_value : DEFAULT_DENOISE;
		append_var_double(script, "strength", "%.2f", denoise);
	}
	if (is_controlnet) {
		double cnet_str = isfinite(data->cnet_strength_value) ? data->cnet_strength_value : DEFAULT_CNET_STRENGTH;
		append_var_double(script, "cnet_strength", "%.2f", cnet_str);
	}
	if (has_flow_shift) {
		append_var_double(script, "flow_shift", "%.1f", flow_shift);
	}
	if (has_clip_skip) {
		g_string_append_printf(script, "    clip_skip = %d\n", data->clip_skip_value);
	}
	if (has_hires) {
		double hires_denoise = isfinite(data->hires_denoise_value) ? data->hires_denoise_value : DEFAULT_HIRES_DENOISE_STR;
		g_string_append_printf(script, "    hires_width = %d\n", hires_width);
		g_string_append_printf(script, "    hires_height = %d\n", hires_height);
		if (!spec.use_qwen_turbo_sigmas) {
			g_string_append_printf(script, "    hires_steps = %d\n", hires_steps);
		}
		append_var_double(script, "hires_strength", "%.2f", hires_denoise);
	}
	if (has_adetailer) {
		int ad_res = data->detector_inpaint_size_value > 0 ? data->detector_inpaint_size_value : DEFAULT_DETECTOR_INPAINT_SIZE;
		int ad_in = data->detector_input_size_value > 0 ? data->detector_input_size_value : DEFAULT_DETECTOR_INPUT_SIZE;
		int ad_pad = data->detector_inpaint_padding_value > 0 ? data->detector_inpaint_padding_value : DEFAULT_DETECTOR_INPAINT_PADDING;
		int ad_blur = data->detector_mask_blur_value > 0 ? data->detector_mask_blur_value : DEFAULT_DETECTOR_MASK_BLUR;
		double ad_conf = isfinite(data->detector_confidence_value) ? data->detector_confidence_value : DEFAULT_DETECTOR_CONFIDENCE;
		double ad_denoise = isfinite(data->detector_denoise_value) ? data->detector_denoise_value : DEFAULT_DETECTOR_DENOISE;
		g_string_append_printf(script, "    ad_width = %d\n", ad_res);
		g_string_append_printf(script, "    ad_height = %d\n", ad_res);
		g_string_append_printf(script, "    ad_size = [%d, %d]\n", ad_res, ad_res);
		append_var_double(script, "ad_confidence", "%.2f", ad_conf);
		g_string_append_printf(script, "    ad_input_size = %d\n", ad_in);
		g_string_append_printf(script, "    ad_padding = %d\n", ad_pad);
		append_var_double(script, "ad_strength", "%.2f", ad_denoise);
		g_string_append_printf(script, "    ad_mask_blur = %d\n", ad_blur);
	}

	g_string_append(script, "    jobs = [\n");
	guint n_jobs = (data->saved_images != NULL && data->saved_images->len > 0) ? data->saved_images->len : 1;
	for (guint i = 0; i < n_jobs; i++) {
		const char *out_p = (data->saved_images != NULL && i < data->saved_images->len)
			? (const char *)g_ptr_array_index(data->saved_images, i)
			: data->output_path;
		g_string_append_printf(script, "        {seed = %" G_GINT64_FORMAT ", path = ", safe_seed_offset(base_seed, i));
		append_json_string(script, out_p);
		g_string_append(script, i + 1 < n_jobs ? "},\n" : "}\n");
	}
	g_string_append(script, "    ]\n");
	g_string_append(script, "}\n\n");

	if (need_fit_ref) g_string_append(script, DGL_FN_FIT_REFERENCE_AREA);
	if (is_moss_edit) g_string_append(script, DGL_FN_FIT_MOSS_REFERENCE);
	if (need_fit_canvas) g_string_append(script, DGL_FN_FIT_CANVAS);
	if (need_latent_mask) g_string_append(script, DGL_FN_LATENT_MASK);
	if (need_slice_sigmas) g_string_append(script, DGL_FN_SLICE_SIGMAS);
	if (is_controlnet && spec.z_image_cnet) g_string_append(script, DGL_FN_Z_IMAGE_CONTROL_HINT);
	if (has_adetailer) {
		g_string_append(script, DGL_FN_ADETAILER_HELPERS);
		append_adetailer_functions(script, &spec, has_flow_shift, has_tiling, tile_w, tile_h);
	}

	if (is_adetailer_existing) {
		g_string_append(script, "fn run_job(job, input_image, regions, vae, ad_predict, rng_type");
		if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", steps, scheduler");
		g_string_append(script, ", method, ad_size, ad_strength, ad_mask_blur");
		if (has_flow_shift) g_string_append(script, ", flow_shift");
		g_string_append(script, ") {\n");
		g_string_append(script, "    refined = fold(regions, input_image, process = refine_region, vae = vae, ad_predict = ad_predict, rng_type = rng_type, seed = job.seed");
		if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", steps = steps, scheduler = scheduler");
		g_string_append(script, ", method = method, ad_size = ad_size, ad_strength = ad_strength, ad_mask_blur = ad_mask_blur");
		if (has_flow_shift) g_string_append(script, ", flow_shift = flow_shift");
		g_string_append(script, ")\n");
		g_string_append(script, "    image::save(job.path, refined)\n");
		g_string_append(script, "    return job.seed\n");
		g_string_append(script, "}\n\n");
	} else {
		g_string_append(script, "fn run_job(job, vae, base, sampling_predict, rng_type");
		if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", steps, scheduler");
		g_string_append(script, ", method");
		if (spec.ref_mode == REF_IMG2IMG || is_inpaint) g_string_append(script, ", strength");
		if (is_inpaint) g_string_append(script, ", denoise_mask");
		if (has_flow_shift) g_string_append(script, ", flow_shift");
		if (has_hires) {
			g_string_append(script, ", hires_predict, hires_width, hires_height");
			if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", hires_steps");
			g_string_append(script, ", hires_strength");
			if (is_inpaint) g_string_append(script, ", hires_denoise_mask");
		}
		if (is_adetailer_generated) {
			g_string_append(script, ", detector, ad_predict, ad_size, ad_confidence, ad_input_size, ad_padding, ad_strength, ad_mask_blur");
		}
		g_string_append(script, ") {\n");
		append_sigmas_expr(script, "full_sigmas", "sampling_predict", "base", "steps", &spec, has_flow_shift);
		if (spec.ref_mode == REF_IMG2IMG || is_inpaint) {
			g_string_append(script, "    sigmas = slice_sigmas_by_strength(full_sigmas, strength)\n");
		} else {
			g_string_append(script, "    sigmas = full_sigmas\n");
		}
		g_string_append(script, "    rng = make_rng(rng_type, seed = job.seed)\n");
		g_string_append(script, "    start = add_noise(sampling_predict, base, tensor::randn_like(base, rng = rng), sigma = sigmas[0])\n");
		if (is_inpaint) {
			g_string_append(script, "    latent = sample(start, sigmas, predict = sampling_predict, method = method, base = base, denoise_mask = denoise_mask, rng = rng)\n");
		} else {
			g_string_append(script, "    latent = sample(start, sigmas, predict = sampling_predict, method = method, rng = rng)\n");
		}

		if (has_hires) {
			int hi = data->hires_upscaler_index;
			if (hi == 1 || hi == 5) {
				const char *px_mode = (hi == 1) ? "lanczos" : "nearest";
				g_string_append(script, "    first_image = vae_decode(vae, dit_to_vae_latents(vae, latent)");
				append_tiling_arg(script, has_tiling, tile_w, tile_h);
				g_string_append(script, ")\n");
				g_string_append_printf(script, "    upscaled_image = tensor::interpolate(first_image, size = [hires_width, hires_height], axes = [1, 2], mode = \"%s\")\n", px_mode);
				g_string_append(script, "    hires_encode_rng = make_rng(rng_type, seed = job.seed)\n");
				g_string_append(script, "    hires_base = vae_to_dit_latents(vae, vae_encode(vae, image::to_f32(upscaled_image, channels = 3), rng = hires_encode_rng");
				append_tiling_arg(script, has_tiling, tile_w, tile_h);
				g_string_append(script, "))\n");
			} else {
				const char *lat_mode = (hi == 3) ? "nearest" : "bilinear";
				const char *aa_arg = (hi == 4) ? ", antialias = true" : "";
				g_string_append(script, "    hires_shape = latent_shape(vae, width = hires_width, height = hires_height)\n");
				g_string_append_printf(script, "    hires_base = tensor::interpolate(latent, size = [hires_shape[0], hires_shape[1]], mode = \"%s\"%s)\n", lat_mode, aa_arg);
			}
			g_string_append(script, "    hires_rng = make_rng(rng_type, seed = job.seed)\n");
			append_sigmas_expr(script, "hires_full_sigmas", "hires_predict", "hires_base", "hires_steps", &spec, has_flow_shift);
			g_string_append(script, "    hires_sigmas = slice_sigmas_by_strength(hires_full_sigmas, hires_strength)\n");
			g_string_append(script, "    hires_start = add_noise(hires_predict, hires_base, tensor::randn_like(hires_base, rng = hires_rng), sigma = hires_sigmas[0])\n");
			if (is_inpaint) {
				g_string_append(script, "    hires_latent = sample(hires_start, hires_sigmas, predict = hires_predict, method = method, base = hires_base, denoise_mask = hires_denoise_mask, rng = hires_rng)\n");
			} else {
				g_string_append(script, "    hires_latent = sample(hires_start, hires_sigmas, predict = hires_predict, method = method, rng = hires_rng)\n");
			}
			g_string_append(script, "    image = vae_decode(vae, dit_to_vae_latents(vae, hires_latent)");
			append_tiling_arg(script, has_tiling, tile_w, tile_h);
			g_string_append(script, ")\n");
		} else {
			g_string_append(script, "    image = vae_decode(vae, dit_to_vae_latents(vae, latent)");
			append_tiling_arg(script, has_tiling, tile_w, tile_h);
			g_string_append(script, ")\n");
		}

		if (is_adetailer_generated) {
			g_string_append(script, "    detections = detections::detect(detector, image, input_size = ad_input_size, confidence = ad_confidence)\n");
			g_string_append(script, "    selected = detections::filter(image, detections, top_k = 4)\n");
			g_string_append(script, "    masks = map(detections::box_masks(image, selected), process = dilate)\n");
			g_string_append(script, "    regions = regions::plan_mask_crops(masks, aspect = ad_size, padding = ad_padding)\n");
			g_string_append(script, "    final_image = fold(regions, image, process = refine_region, vae = vae, ad_predict = ad_predict, rng_type = rng_type, seed = job.seed");
			if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", steps = steps, scheduler = scheduler");
			g_string_append(script, ", method = method, ad_size = ad_size, ad_strength = ad_strength, ad_mask_blur = ad_mask_blur");
			if (has_flow_shift) g_string_append(script, ", flow_shift = flow_shift");
			g_string_append(script, ")\n");
			g_string_append(script, "    image::save(job.path, final_image)\n");
		} else {
			g_string_append(script, "    image::save(job.path, image)\n");
		}
		g_string_append(script, "    return job.seed\n");
		g_string_append(script, "}\n\n");
	}

	g_string_append(script, "fn main() {\n");

	const char *diff_loader = spec.use_unet_loader ? "load_unet" : "load_dit";
	const char *diff_attn = get_attn_type(data->flash_attn_value, TRUE);
	const char *other_attn = get_attn_type(data->flash_attn_value, FALSE);
	gboolean has_loras = loras->len > 0;
	gboolean apply_loras_to_text = has_loras && spec.apply_lora_to_text && data->apply_lora_to_te_enabled;

	g_string_append_printf(script, "    %s = %s(model_path", has_loras ? "base_model" : "model", diff_loader);
	append_loader_common_opts(
		script, spec.dgl_family, FALSE, spec.wtype, spec.model_args,
		data->model_runtime_backend_index, data->model_param_backend_index, diff_attn
	);
	g_string_append(script, ")\n");

	const char *te_primary_var = "model_path";
	if (spec.te_uses_model_path) {
		te_primary_var = "model_path";
	} else if (spec.te_uses_clip_l_as_path) {
		if (clip_l_full_path != NULL) {
			te_primary_var = "clip_l_path";
		} else if (text_full_path != NULL) {
			te_primary_var = "text_path";
		} else {
			te_primary_var = "model_path";
		}
	} else {
		te_primary_var = (text_full_path != NULL) ? "text_path" : "model_path";
	}

	g_string_append_printf(script, "    %s = load_text_encoder(%s", apply_loras_to_text ? "base_text" : "text", te_primary_var);
	append_loader_common_opts(script, spec.dgl_family, spec.use_family_from, spec.wtype, spec.model_args,
		data->te_runtime_backend_index, data->te_param_backend_index, other_attn);
	if (clip_l_full_path != NULL) g_string_append(script, ", clip_l_path = clip_l_path");
	if (clip_g_full_path != NULL) g_string_append(script, ", clip_g_path = clip_g_path");
	if (spec.use_t5_path && text_full_path != NULL) g_string_append(script, ", t5_path = text_path");
	if (vision_full_path != NULL) g_string_append(script, ", vision_path = vision_path");
	if (tokenizer_full_path != NULL) g_string_append(script, ", tokenizer = tokenizer_path");
	g_string_append(script, ")\n");

	const char *vae_loader = spec.use_taesd ? "load_tae" : "load_vae";
	const char *vae_var = (vae_full_path != NULL) ? "vae_path" : "model_path";
	g_string_append_printf(script, "    vae = %s(%s", vae_loader, vae_var);
	append_loader_common_opts(script, spec.dgl_family, spec.use_family_from, spec.wtype, spec.model_args,
		data->vae_runtime_backend_index, data->vae_param_backend_index, other_attn);
	g_string_append(script, ")\n");

	if (has_loras) {
		const char *lora_mode = get_lora_apply_mode(data->lora_apply_mode_value);
		g_string_append(script, "    loras = load_loras(lora_paths)\n");
		g_string_append(script, "    model = apply_loras(base_model, loras, weights = lora_strengths");
		if (lora_mode != NULL) g_string_append_printf(script, ", mode = \"%s\"", lora_mode);
		g_string_append(script, ")\n");
		if (apply_loras_to_text) {
			g_string_append(script, "    text = apply_loras(base_text, loras, weights = lora_strengths");
			if (lora_mode != NULL) g_string_append_printf(script, ", mode = \"%s\"", lora_mode);
			g_string_append(script, ", require_match = false)\n");
		}
	}

	if (is_controlnet) {
		g_string_append(script, "    control = controlnet::load(cnet_path");
		append_loader_common_opts(script, spec.z_image_cnet ? "z_image" : NULL, FALSE, NULL, NULL,
			data->cnet_runtime_backend_index, data->cnet_param_backend_index, other_attn);
		g_string_append(script, ")\n");
	}

	if (has_adetailer) {
		g_string_append(script, "    detector = load_detector(detector_path");
		const char *det_backend = get_explicit_backend(data->detector_runtime_backend_index);
		if (det_backend != NULL) g_string_append_printf(script, ", backend = \"%s\"", det_backend);
		const char *det_pbackend = get_explicit_backend(data->detector_param_backend_index);
		if (det_pbackend != NULL) g_string_append_printf(script, ", params_backend = \"%s\"", det_pbackend);
		g_string_append(script, ")\n");

		g_string_append_printf(script, "    ad_pos_cond = encode_prompt(text, detail_prompt, width = ad_width, height = ad_height%s)\n",
			has_clip_skip ? ", clip_skip = clip_skip" : "");
		if (use_cfg) {
			g_string_append_printf(script, "    ad_neg_cond = encode_prompt(text, detail_negative_prompt, width = ad_width, height = ad_height%s)\n",
				has_clip_skip ? ", clip_skip = clip_skip" : "");
			g_string_append(script, "    ad_pos_pred = predictor(model, ad_pos_cond)\n");
			g_string_append_printf(script, "    ad_neg_pred = predictor(model, ad_neg_cond%s)\n",
				spec.moss_skip_layer ? ", skip_layers = [22]" : "");
			g_string_append(script, "    ad_predict = cfg(ad_pos_pred, ad_neg_pred, scale = cfg_scale)\n");
		} else {
			g_string_append(script, "    ad_predict = predictor(model, ad_pos_cond)\n");
		}
	}

	if (is_adetailer_existing) {
		g_string_append(script, "    input_image = image::load(input_path)\n");
		g_string_append(script, "    detections = detections::detect(detector, input_image, input_size = ad_input_size, confidence = ad_confidence)\n");
		g_string_append(script, "    selected = detections::filter(input_image, detections, top_k = 4)\n");
		g_string_append(script, "    masks = map(detections::box_masks(input_image, selected), process = dilate)\n");
		g_string_append(script, "    regions = regions::plan_mask_crops(masks, aspect = ad_size, padding = ad_padding)\n");
		g_string_append(script, "    results = map(jobs, process = run_job, input_image = input_image, regions = regions, vae = vae, ad_predict = ad_predict, rng_type = rng_type");
		if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", steps = steps, scheduler = scheduler");
		g_string_append(script, ", method = method, ad_size = ad_size, ad_strength = ad_strength, ad_mask_blur = ad_mask_blur");
		if (has_flow_shift) g_string_append(script, ", flow_shift = flow_shift");
		g_string_append(script, ")\n");
		g_string_append(script, "    return results\n");
		g_string_append(script, "}\n");
	} else {
		gboolean use_ref_latents = FALSE;
		gboolean force_ref_timestep_zero = FALSE;
		const char *ref_index_mode = NULL;
		const char *ref_rope_anchor = NULL;
		const char *media_var = NULL;
		gboolean use_moss_binding = FALSE;

		if (is_controlnet) {
			g_string_append(script, "    cnet_source = image::load(input_path)\n");
			g_string_append(script, "    cnet_fitted = fit_canvas(cnet_source, width, height, mode = \"bilinear\")\n");
			if (spec.z_image_cnet) {
				g_string_append(script, "    cnet_rng = make_rng(rng_type, seed = base_seed)\n");
				g_string_append(script, "    cnet_hint = z_image_control_hint(vae, image::to_f32(cnet_fitted, channels = 3), cnet_rng)\n");
			} else {
				g_string_append(script, "    cnet_hint = image::to_f32(cnet_fitted, channels = 3)\n");
			}
			g_string_append(script, "    base_latent = tensor::zeros(latent_shape(vae, width = width, height = height))\n");
		} else if (is_inpaint) {
			g_string_append(script, "    input_raw = image::load(input_path)\n");
			g_string_append(script, "    source_img = fit_canvas(input_raw, width, height, mode = \"bilinear\")\n");
			g_string_append(script, "    mask_gray = tensor::grayscale(image::load(mask_path), axis = 0)\n");
			g_string_append(script, "    mask_bin = tensor::threshold(mask_gray, threshold = 128, low = 0, high = 255)\n");
			g_string_append(script, "    mask_region = fit_canvas(mask_bin, width, height, mode = \"nearest_exact\")\n");
			g_string_append(script, "    src_pixels = image::to_f32(source_img, channels = 3)\n");
			g_string_append(script, "    encode_rng = make_rng(rng_type, seed = base_seed)\n");
			g_string_append(script, "    base_latent = vae_to_dit_latents(vae, vae_encode(vae, src_pixels, rng = encode_rng");
			append_tiling_arg(script, has_tiling, tile_w, tile_h);
			g_string_append(script, "))\n");
			g_string_append(script, "    region_latent = latent_mask(mask_region, like = base_latent)\n");
			g_string_append(script, "    denoise_mask = tensor::max_pool2d(region_latent, kernel = [3, 3], padding_before = [1, 1])\n");
			if (use_inpaint_concat) {
				g_string_append(script, "    masked_pixels = tensor::lerp(src_pixels, 0.5, image::to_f32(mask_region))\n");
				g_string_append(script, "    cond_image = vae_to_dit_latents(vae, vae_encode(vae, masked_pixels, rng = encode_rng");
				append_tiling_arg(script, has_tiling, tile_w, tile_h);
				g_string_append(script, "))\n");
				g_string_append(script, "    concat_cond = tensor::concat([region_latent, cond_image], axis = 2)\n");
			}
		} else if (spec.ref_mode == REF_IMG2IMG) {
			g_string_append(script, "    input_raw = image::load(input_path)\n");
			g_string_append(script, "    source_img = fit_canvas(input_raw, width, height, mode = \"bilinear\")\n");
			g_string_append(script, "    encode_rng = make_rng(rng_type, seed = base_seed)\n");
			g_string_append(script, "    base_latent = vae_to_dit_latents(vae, vae_encode(vae, image::to_f32(source_img, channels = 3), rng = encode_rng");
			append_tiling_arg(script, has_tiling, tile_w, tile_h);
			g_string_append(script, "))\n");
		} else if (spec.ref_mode == REF_MOSS_INLINE) {
			g_string_append(script, "    subject_image = image::load(input_path)\n");
			g_string_append(script, "    base_latent = tensor::zeros(latent_shape(vae, width = width, height = height))\n");
			use_moss_binding = TRUE;
		} else if (need_fit_ref || is_moss_edit) {
			int ref_channels = (spec.ref_mode == REF_QWEN21_EDIT) ? 4 : 3;
			g_string_append(script, "    reference_0 = image::load(input_path)\n");
			g_string_append(script, "    encode_rng = make_rng(rng_type, seed = base_seed)\n");
			g_string_append(script, "    base_latent = tensor::zeros(latent_shape(vae, width = width, height = height))\n");
			g_string_append_printf(script, "    reference_0_original = image::to_f32(reference_0, channels = %d)\n", ref_channels);
			if (is_moss_edit) {
				g_string_append(script, "    reference_0_pixels = fit_moss_reference(reference_0_original)\n");
			} else if (spec.ref_mode == REF_QWEN21_EDIT) {
				g_string_append(script, "    reference_0_pixels = fit_reference_area(reference_0_original, width * height, 32, mode = \"bilinear\")\n");
			} else {
				int ref_factor = (spec.ref_mode == REF_QWEN_EDIT) ? 32 : 16;
				g_string_append_printf(script, "    reference_0_pixels = fit_reference_area(reference_0_original, math::min(1048576, width * height), %d, mode = \"bilinear\")\n", ref_factor);
			}
			g_string_append(script, "    reference_latent_0 = vae_to_dit_latents(vae, vae_encode(vae, reference_0_pixels, rng = encode_rng");
			append_tiling_arg(script, has_tiling, tile_w, tile_h);
			g_string_append(script, "))\n");
			use_ref_latents = TRUE;
			force_ref_timestep_zero = (spec.ref_mode == REF_KREA2_EDIT || is_moss_edit);
			if (spec.ref_mode != REF_KONTEXT) {
				ref_index_mode = "increase";
			}
			if (spec.ref_mode == REF_MOSS_EDIT_HQ) {
				ref_rope_anchor = "image_start";
			} else if (spec.ref_mode == REF_MOSS_EDIT_CHINOLL) {
				ref_rope_anchor = "text_start";
			}
			if (spec.ref_mode == REF_KREA2_EDIT || spec.ref_mode == REF_QWEN21_EDIT) {
				media_var = "reference_0_pixels";
			} else if (spec.ref_mode == REF_QWEN_EDIT || spec.ref_mode == REF_MOSS_EDIT_HQ) {
				media_var = "reference_0_original";
			}
		} else {
			g_string_append(script, "    base_latent = tensor::zeros(latent_shape(vae, width = width, height = height))\n");
		}

		g_string_append(script, "    pos_cond_raw = encode_prompt(text, prompt, width = width, height = height");
		if (has_clip_skip) g_string_append(script, ", clip_skip = clip_skip");
		if (media_var != NULL) g_string_append_printf(script, ", media = [%s]", media_var);
		if (use_moss_binding) g_string_append(script, ", image_bindings = {subject = subject_image}");
		g_string_append(script, ")\n");

		if (use_cfg) {
			g_string_append(script, "    neg_cond_raw = encode_prompt(text, negative_prompt, width = width, height = height");
			if (has_clip_skip) g_string_append(script, ", clip_skip = clip_skip");
			if (media_var != NULL) g_string_append_printf(script, ", media = [%s]", media_var);
			g_string_append(script, ")\n");
		}

		const char *pos_cond_var = "pos_cond_raw";
		const char *neg_cond_var = "neg_cond_raw";
		if (is_controlnet) {
			g_string_append(script, "    pos_cond = controlnet::apply(pos_cond_raw, control, cnet_hint, strength = cnet_strength)\n");
			pos_cond_var = "pos_cond";
			if (use_cfg) {
				g_string_append(script, "    neg_cond = controlnet::apply(neg_cond_raw, control, cnet_hint, strength = cnet_strength)\n");
				neg_cond_var = "neg_cond";
			}
		}

		g_string_append_printf(script, "    pos_pred = predictor(model, %s", pos_cond_var);
		append_predictor_args(script, use_inpaint_concat, use_ref_latents, ref_index_mode, ref_rope_anchor, force_ref_timestep_zero);
		g_string_append(script, ")\n");

		if (use_cfg) {
			g_string_append_printf(script, "    neg_pred = predictor(model, %s", neg_cond_var);
			append_predictor_args(script, use_inpaint_concat, use_ref_latents, ref_index_mode, ref_rope_anchor, force_ref_timestep_zero);
			if (spec.moss_skip_layer) g_string_append(script, ", skip_layers = [22]");
			g_string_append(script, ")\n");
			g_string_append(script, "    sampling_predict = cfg(pos_pred, neg_pred, scale = cfg_scale)\n");
		} else {
			g_string_append(script, "    sampling_predict = pos_pred\n");
		}

		const char *hires_predict_var = "sampling_predict";
		if (has_hires) {
			if (is_controlnet) {
				g_string_append(script, "    hires_cnet_fitted = fit_canvas(cnet_source, hires_width, hires_height, mode = \"bilinear\")\n");
				if (spec.z_image_cnet) {
					g_string_append(script, "    hires_cnet_rng = make_rng(rng_type, seed = base_seed)\n");
					g_string_append(script, "    hires_cnet_hint = z_image_control_hint(vae, image::to_f32(hires_cnet_fitted, channels = 3), hires_cnet_rng)\n");
				} else {
					g_string_append(script, "    hires_cnet_hint = image::to_f32(hires_cnet_fitted, channels = 3)\n");
				}
				g_string_append(script, "    hires_pos_cond = controlnet::apply(pos_cond_raw, control, hires_cnet_hint, strength = cnet_strength)\n");
				g_string_append(script, "    hires_pos_pred = predictor(model, hires_pos_cond)\n");
				if (use_cfg) {
					g_string_append(script, "    hires_neg_cond = controlnet::apply(neg_cond_raw, control, hires_cnet_hint, strength = cnet_strength)\n");
					g_string_append_printf(script, "    hires_neg_pred = predictor(model, hires_neg_cond%s)\n",
						spec.moss_skip_layer ? ", skip_layers = [22]" : "");
					g_string_append(script, "    hires_predict = cfg(hires_pos_pred, hires_neg_pred, scale = cfg_scale)\n");
				} else {
					g_string_append(script, "    hires_predict = hires_pos_pred\n");
				}
				hires_predict_var = "hires_predict";
			} else if (is_inpaint) {
				g_string_append(script, "    hires_mask_region = fit_canvas(mask_bin, hires_width, hires_height, mode = \"nearest_exact\")\n");
				g_string_append(script, "    hires_dummy_base = tensor::zeros(latent_shape(vae, width = hires_width, height = hires_height))\n");
				g_string_append(script, "    hires_region_latent = latent_mask(hires_mask_region, like = hires_dummy_base)\n");
				g_string_append(script, "    hires_denoise_mask = tensor::max_pool2d(hires_region_latent, kernel = [3, 3], padding_before = [1, 1])\n");
				if (use_inpaint_concat) {
					g_string_append(script, "    hires_src_img = fit_canvas(input_raw, hires_width, hires_height, mode = \"bilinear\")\n");
					g_string_append(script, "    hires_src_pixels = image::to_f32(hires_src_img, channels = 3)\n");
					g_string_append(script, "    hires_masked_pixels = tensor::lerp(hires_src_pixels, 0.5, image::to_f32(hires_mask_region))\n");
					g_string_append(script, "    hires_encode_rng = make_rng(rng_type, seed = base_seed)\n");
					g_string_append(script, "    hires_cond_image = vae_to_dit_latents(vae, vae_encode(vae, hires_masked_pixels, rng = hires_encode_rng");
					append_tiling_arg(script, has_tiling, tile_w, tile_h);
					g_string_append(script, "))\n");
					g_string_append(script, "    hires_concat_cond = tensor::concat([hires_region_latent, hires_cond_image], axis = 2)\n");
					g_string_append(script, "    hires_pos_pred = predictor(model, pos_cond_raw, concat = hires_concat_cond)\n");
					if (use_cfg) {
						g_string_append_printf(script, "    hires_neg_pred = predictor(model, neg_cond_raw, concat = hires_concat_cond%s)\n",
							spec.moss_skip_layer ? ", skip_layers = [22]" : "");
						g_string_append(script, "    hires_predict = cfg(hires_pos_pred, hires_neg_pred, scale = cfg_scale)\n");
					} else {
						g_string_append(script, "    hires_predict = hires_pos_pred\n");
					}
					hires_predict_var = "hires_predict";
				}
			}
		}

		g_string_append(script, "    results = map(jobs, process = run_job, vae = vae, base = base_latent, sampling_predict = sampling_predict, rng_type = rng_type");
		if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", steps = steps, scheduler = scheduler");
		g_string_append(script, ", method = method");
		if (spec.ref_mode == REF_IMG2IMG || is_inpaint) g_string_append(script, ", strength = strength");
		if (is_inpaint) g_string_append(script, ", denoise_mask = denoise_mask");
		if (has_flow_shift) g_string_append(script, ", flow_shift = flow_shift");
		if (has_hires) {
			g_string_append_printf(script, ", hires_predict = %s, hires_width = hires_width, hires_height = hires_height", hires_predict_var);
			if (!spec.use_qwen_turbo_sigmas) g_string_append(script, ", hires_steps = hires_steps");
			g_string_append(script, ", hires_strength = hires_strength");
			if (is_inpaint) g_string_append(script, ", hires_denoise_mask = hires_denoise_mask");
		}
		if (is_adetailer_generated) {
			g_string_append(script, ", detector = detector, ad_predict = ad_predict, ad_size = ad_size, ad_confidence = ad_confidence, ad_input_size = ad_input_size, ad_padding = ad_padding, ad_strength = ad_strength, ad_mask_blur = ad_mask_blur");
		}
		g_string_append(script, ")\n");
		g_string_append(script, "    return results\n");
		g_string_append(script, "}\n");
	}

	if (cache_key_out != NULL) {
		*cache_key_out = build_model_cache_key(
			data, &spec,
			model_full_path, vae_full_path, text_full_path,
			clip_l_full_path, clip_g_full_path, vision_full_path,
			tokenizer_full_path, cnet_full_path, detector_full_path,
			loras);
	}

	g_free(model_full_path);
	g_free(vae_full_path);
	g_free(text_full_path);
	g_free(clip_l_full_path);
	g_free(clip_g_full_path);
	g_free(vision_full_path);
	g_free(tokenizer_full_path);
	g_free(cnet_full_path);
	g_free(detector_full_path);
	g_free(dgl_pos_prompt);
	g_free(dgl_neg_prompt);
	g_free(dgl_detail_pos);
	g_free(dgl_detail_neg);
	g_ptr_array_unref(loras);

	return g_string_free(script, FALSE);
}

char *gen_dgl_script(GenerationSnapshotData *data, char **cache_key_out)
{
	if (cache_key_out != NULL) *cache_key_out = NULL;
	if (data == NULL) {
		g_printerr("[E] Invalid generation data passed to gen_dgl_script.\n");
		return NULL;
	}

	g_clear_pointer(&data->output_path, g_free);

	char *script = build_gen_dgl_source(data, cache_key_out);
	if (script == NULL) return NULL;

	if (data->update_cache_enabled) update_cache(data);

	return script;
}

char *gen_upscale_dgl_script(const GenerationSnapshotData *data, const char *input, const char *output)
{
	if (data == NULL || input == NULL || output == NULL || !is_selected_value(data->upscaler_filename)) return NULL;

	int repeats = data->upscale_passes_value > 0 ? data->upscale_passes_value : DEFAULT_RP_UPSCALE;
	char *upscaler_full_path = g_strdup_printf("%s/%s", UPSCALES_PATH, data->upscaler_filename);

	GString *script = g_string_sized_new(512);
	g_string_append(script, DGL_VERSION_HEADER);
	g_string_append(script, "\nvar {\n");
	append_var_string(script, "upscaler_path", upscaler_full_path);
	append_var_string(script, "input_path", input);
	append_var_string(script, "output_path", output);
	g_string_append_printf(script, "    repeats = %d\n", repeats);
	g_string_append(script, "}\n\n");

	g_string_append(script, DGL_FN_RUN_UPSCALE);

	g_string_append(script, "fn main() {\n");
	g_string_append(script, "    upscaler = load_upscaler(upscaler_path");

	const char *up_backend = get_explicit_backend(data->upscaler_runtime_backend_index);
	if (up_backend != NULL) g_string_append_printf(script, ", backend = \"%s\"", up_backend);
	const char *up_pbackend = get_explicit_backend(data->upscaler_param_backend_index);
	if (up_pbackend != NULL) g_string_append_printf(script, ", params_backend = \"%s\"", up_pbackend);

	g_string_append(script, ")\n");
	g_string_append(script, "    image = image::load(input_path)\n");
	g_string_append(script, "    output = fold(tensor::to_list(tensor::arange(0, repeats)), image, process = run_upscale, upscaler = upscaler)\n");
	g_string_append(script, "    image::save(output_path, output)\n");
	g_string_append(script, "    return repeats\n");
	g_string_append(script, "}\n");

	g_free(upscaler_full_path);

	return g_string_free(script, FALSE);
}
