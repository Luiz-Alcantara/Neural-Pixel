#include <gtk/gtk.h>
#include <gio/gio.h>
#include "constants.h"
#include "cmd_generator.h"
#include "file_utils.h"
#include "png_utils.h"
#include "structs.h"
#include "str_utils.h"
#include "toast_notification.h"
#include "widgets_cb.h"

static void start_generation(gpointer user_data);

static gboolean is_it_unit (const char *part1, const char *part2)
{
	return g_strcmp0(part1, "it") == 0 || g_strcmp0(part2, "it") == 0;
}

static gboolean parse_progress (const char *text, int *step, int *steps, float *value, char unit1[10], char unit2[10])
{
	int n = sscanf(text, " %d/%d - %f%9[^/]/%9[!-~]", step, steps, value, unit1, unit2);
	return n == 5 && is_it_unit(unit1, unit2);
}

static void get_adapters_strings(GtkWidget *adapter_box, char **pos_out, char **neg_out)
{
	GString *pos = g_string_new("");
	GString *neg = g_string_new("");

	for (GtkWidget *card = gtk_widget_get_first_child(adapter_box); card != NULL; card = gtk_widget_get_next_sibling(card)) {
		const char *name = g_object_get_data(G_OBJECT(card), "adapter-name");
		if (name == NULL) continue;

		int adapter_type = GPOINTER_TO_INT(g_object_get_data(G_OBJECT(card), "adapter-type"));

		if (adapter_type == 1) {
			GtkSpinButton *spin = g_object_get_data(G_OBJECT(card), "adapter-spin");
			if (spin != NULL) {
				gchar spin_value_buf[G_ASCII_DTOSTR_BUF_SIZE];
				g_ascii_formatd(spin_value_buf, sizeof(spin_value_buf), "%.2f", gtk_spin_button_get_value(spin));
				g_string_append_printf(pos, " <lora:%s:%s>", name, spin_value_buf);
			}
		} else if (adapter_type == 0) {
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

	*pos_out = g_string_free(pos, FALSE);
	*neg_out = g_string_free(neg, FALSE);
}

static char *get_dd_selected_strdup(GtkDropDown *dd, const char *fallback)
{
	GObject *sel = gtk_drop_down_get_selected_item(dd);

	if (sel && GTK_IS_STRING_OBJECT(sel)) return g_strdup(gtk_string_object_get_string(GTK_STRING_OBJECT(sel)));
	return g_strdup(fallback);
}

static void handle_stderr(GObject* stream_obj, GAsyncResult* res, gpointer user_data)
{
	SDProcessErrorData *data = user_data;
	if (*data->sdpid == 0) {
		if (data->err_pipe_stream) {
			g_input_stream_close(G_INPUT_STREAM(data->err_pipe_stream), NULL, NULL);
			g_object_unref(data->err_pipe_stream);
			data->err_pipe_stream = NULL;
		}
		g_free(data);
		return;
	}
	
	GError *error = NULL;
	char *err_string = g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(stream_obj), res, NULL, &error);
	
	if (error) {
		g_printerr("Error reading line: %s\n", error->message);
		g_error_free(error);
	} else if (err_string) {
		if (data->verbose_bool && *data->verbose_bool == ENABLED_OPT) {
			printf("%s\n", err_string);
		}
		
		int n_error;
		int n_error1;
		int n_error2;
		int n_error3;
		char file_name[256];
		char backend_str[16];
					
		if (sscanf(err_string, "[E] model metadata validation failed --- diffusion_engine.cpp:%i", &n_error1) == 1) {
			show_simple_message(data->win, "Error loading model", "Model metadata validation failed", 1);
		}
		
		if (sscanf(err_string, "[ERROR] stable-diffusion.cpp:%i  - init model loader from file failed: '%255[^']'",
		&n_error, file_name) == 2) {
			char error_dialog_text[16 + strlen(file_name)];
			strcpy(error_dialog_text, "Error loading: ");
			strcat(error_dialog_text, file_name);
			show_simple_message(data->win, "Error loading file", error_dialog_text, 1);
		}
		
		if (sscanf(err_string, "[ERROR] stable-diffusion.cpp:%i  - load tensors from model loader failed",
		&n_error2) == 1) {
			show_simple_message(data->win, "Error loading model", "Error loading tensors from model", 1);
		}
		
		if (sscanf(err_string, "[ERROR] stable-diffusion.cpp:%i  - backend config failed: backend '%15[^']' was not found",
		&n_error3, backend_str) == 2) {
			char error_dialog_text[27 + strlen(backend_str)];
			snprintf(error_dialog_text, sizeof(error_dialog_text), "Backend: '%s' was not found.", backend_str);
			show_simple_message(data->win, "Error starting backend", error_dialog_text, 1);
		}
		
		g_free(err_string);
		g_data_input_stream_read_line_async(data->err_pipe_stream, G_PRIORITY_DEFAULT, NULL, handle_stderr, user_data);
	} else {
		if (data->err_pipe_stream) {
			g_input_stream_close(G_INPUT_STREAM(data->err_pipe_stream), NULL, NULL);
			g_object_unref(data->err_pipe_stream);
			data->err_pipe_stream = NULL;
		}
		g_free(data);
		return;
	}
}

static void show_progress(GObject* stream_obj, GAsyncResult* res, gpointer user_data)
{
	SDProcessOutputData *data = user_data;
	
	GError *error = NULL;
	gssize bytes_read = g_input_stream_read_finish(G_INPUT_STREAM(stream_obj), res, &error);
	
	if (error) {
		g_printerr("Error reading line: %s\n", error->message);
		g_error_free(error);
	} else if (bytes_read > 0) {
		g_string_append_len(data->stdout_string, data->read_buffer, bytes_read);

		gsize r = 0, w = 0;

		while (r < data->stdout_string->len) {
			if (data->stdout_string->str[r] != '\0') { data->stdout_string->str[w++] = data->stdout_string->str[r]; }
			r++;
		}

		data->stdout_string->len = w;
		data->stdout_string->str[w] = '\0';

		while (TRUE) {
			gsize buf_len = data->stdout_string->len;
			char *buf = data->stdout_string->str;
			
			char *clear_escape = g_strstr_len(buf, buf_len, "\033[K");
			char *return_escape = memchr(buf, '\r', buf_len);
			char *newline_escape = memchr(buf, '\n', buf_len);
			
			char *progress_cr  = NULL;
			char *progress_esc = NULL;
		
			if (clear_escape) {
				const char *p = clear_escape;
				while (p > buf) {
					--p;
					if (*p == '\n') { break; }
					if (*p == '\r') {
						progress_cr  = (char *)p;
						progress_esc = clear_escape;
						break;
					}
				}
			}
		
			if (newline_escape && (!progress_esc || newline_escape < progress_cr)) {
				size_t end_index = newline_escape - buf;
				char *line = g_strndup(buf, end_index);
				
				// Avoid "unused lora tensor" span
				if (data->verbose_bool && *data->verbose_bool == ENABLED_OPT && strstr(line, "[W] unused lora tensor") == NULL) printf("%s\n", line);

				const char *lora_error_prefix = "[W] can not found lora ";
				const char *lora_error_start = strstr(line, lora_error_prefix);

				if (lora_error_start) {
					const char *path_start = lora_error_start + strlen(lora_error_prefix);
					const char *lora_error_end = strstr(path_start, " --- ");

					if (lora_error_end) {
						char *lora_path = g_strndup(path_start, lora_error_end - path_start);
						char *filename = g_path_get_basename(lora_path);

						if (filename && *filename && strcmp(filename, ".") != 0) {
							char *error_dialog_text = g_strdup_printf(
							"LoRA: '%s' was not found.\nGeneration will proceed without it.",
							filename);

							show_simple_message(data->win, "LoRA not found", error_dialog_text, 1);
							g_free(error_dialog_text);
						}
						g_free(filename);
						g_free(lora_path);
					}
				}

				if (strstr(line, "- ADetailer detected") !=NULL) {
					int n_detected_obj;
				
					if (sscanf(line,
					"[I] ADetailer detected %d object(s), taking %*fs --- detailer.cpp:%*i",
					&n_detected_obj) == 1) {
						gtk_label_set_text(GTK_LABEL(data->generation_label), "Encoding...");
						data->is_generating_latent = 0;
						data->is_img2img_encoding = 1;
					}
				} else if (strstr(line, "target") != NULL) {
					int n_img2img_tiles;
		
					if (sscanf(line,
					"[I] target t_enc is %d steps --- image.cpp:%*d",
					&n_img2img_tiles) == 1) {
						gtk_label_set_text(GTK_LABEL(data->generation_label), "Encoding...");
						data->is_img2img_encoding = 1;
					}
				} else if (strstr(line, "encode_first_stage completed, taking") != NULL && data->is_img2img_encoding) {
					data->is_img2img_encoding = 0;
					data->img2img_enc_completed = 1;
					gtk_label_set_text(GTK_LABEL(data->generation_label), "Generating...");
				} else if (strstr(line, "generating image:") != NULL) {
					int n_current_image;
					int n_total_images;
		
					if (sscanf(line,
					"[I] generating image: %d/%d - seed %*d --- image.cpp:%*d",
					&n_current_image, &n_total_images) == 2) {
						gtk_label_set_text(GTK_LABEL(data->generation_label), "Generating...");
						data->is_generating_latent = 1;
						data->n_current_image = n_current_image;
						data->n_total_images = n_total_images;
					} else {
						g_printerr("Error: Could not parse batch size from line: %s\n", line);
					}
				} else if (strstr(line, "latent images completed, taking") != NULL && data->n_current_image == data->n_total_images) {
					data->is_generating_latent = 0;
					data->gen_latent_completed = 1;
					gtk_label_set_text(GTK_LABEL(data->generation_label), "Processing...");
				} else if (strstr(line, "decoding") != NULL) {
					int n_dec_latents;
		
					if (sscanf(line,
					"[I] decoding %d latents --- image.cpp:%*d",
					&n_dec_latents) == 1) {
						data->is_decoding_latents = 1;
						gtk_label_set_text(GTK_LABEL(data->generation_label), "Decoding...");
						data->n_current_latent++;
					}
				} else if (strstr(line, "decoded, taking") != NULL && data->is_decoding_latents) {
					int y;
					
					if (sscanf(line,
					"[I] latent %d decoded, taking %*fs --- image.cpp:%*d",
					&y) == 1) {
						if (y < data->n_total_images) data->n_current_latent = y + 1;
					}
				} else if (strstr(line, "generate_image completed in") != NULL && data->is_decoding_latents) {
					data->n_current_latent = 0;
					data->n_current_hires = 0;
					data->n_current_upscale = 0;
					data->is_decoding_latents = 0;
					data->dec_latents_completed = 1;
					
					double gen_seconds;
					
					if (sscanf(line,
					"[I] generate_image completed in %lfs --- image.cpp:%*d",
					&gen_seconds) == 1) {
						*(data->total_time) += (int)gen_seconds;
					} else {
						g_printerr("Error: Could not extract time from string: '%s'\n", line);
					}
				} else if (data->is_hires_fix == 1 && strstr(line, "hires") != NULL) {
					int n_current_highres;
					
					if (sscanf(line,
					"[I] hires sampling %d/%*d completed, taking %*fs --- image.cpp:%*d",
					&n_current_highres) == 1) {
						if (data->n_current_hires != n_current_highres) data->n_current_hires = n_current_highres;
						data->is_hires_fix = 0;
					}
				} else if (data->is_hires_fix == 0 && strstr(line, "hires") != NULL) {
					char str_01[32];
					char str_02[32];
					
					if (sscanf(line, "[I] hires %15s image upscale %*dx%*d -> %*dx%*d --- image.cpp:%*d", str_01) == 1 ||
					sscanf(line, "hires %15s image upscale %*dx%*d -> %*dx%*d --- image.cpp:%*d", str_01) == 1 ||
					sscanf(line, "[I] hires %15s upscale %*dx%*d -> %*dx%*d --- image.cpp:%*d", str_01) == 1 ||
					sscanf(line, "hires %15s upscale %*dx%*d -> %*dx%*d --- image.cpp:%*d", str_01) == 1 ||
					sscanf(line, "[I] hires %15s (%15[^)]) upscale %*dx%*d -> %*dx%*d --- image.cpp:%*d", str_01, str_02) == 2 ||
					sscanf(line, "hires %15s (%15[^)]) upscale %*dx%*d -> %*dx%*d --- image.cpp:%*d", str_01, str_02) == 2) {
						data->is_hires_fix = 1;
						gtk_label_set_text(GTK_LABEL(data->generation_label), "HiRes Refining...");
						data->n_current_hires++;
					}
				} else if (strstr(line, "upscaling from") != NULL) {
					data->is_hires_fix = 0;
					data->is_upscaling = 1;
					int x;
		
					if (sscanf(line,
					"[I] upscaling from (%*d x %*d) to (%*d x %*d) --- upscaler.cpp:%d",
					&x) == 1 ) {
						gtk_label_set_text(GTK_LABEL(data->generation_label), "Upscaling...");
						data->n_current_upscale++;
					}
				} else if (strstr(line, "input_image_tensor upscaled, taking") != NULL) {
					double upscale_seconds;
					
					if (sscanf(line,
					"[I] input_image_tensor upscaled, taking %lfs --- upscaler.cpp:%*d",
					&upscale_seconds) == 1 ) {
						*(data->total_time) += (int)upscale_seconds;
					} else {
						g_printerr("Error: Could not extract time from string: '%s'\n", line);
					}
				}
				
				g_free(line);
				g_string_erase(data->stdout_string, 0, end_index + 1);
				continue;
			}
		
			if (progress_esc) {
				size_t end_index = (progress_esc - buf) + 3;
				
				size_t seg_len   = progress_esc - progress_cr;
				char *raw_string = g_strndup(progress_cr, seg_len + 3);
				
				char *final_string = raw_string;
				
				if (final_string) {
					if (data->verbose_bool && *data->verbose_bool == ENABLED_OPT)
					printf("%s\n", final_string);
					
					const char *last_pipe = strrchr(final_string, '|');
					if (last_pipe) {
						int step, steps;
						float time_or_speed;
						char unit_part1[10], unit_part2[10];

						if (parse_progress(last_pipe + 1, &step, &steps, &time_or_speed, unit_part1, unit_part2)) {
							int percentage = (int)(((float)step / steps) * 100 + 0.5f);
							char progress_label[96];
							int written = 0;

							if (data->is_img2img_encoding) {
								written = snprintf(progress_label, sizeof(progress_label),
									"Encoding %d%% (1/1) @ %.1f%s/%s",
									percentage, time_or_speed, unit_part1, unit_part2);	
							} else if (data->is_generating_latent) {
								written = snprintf(progress_label, sizeof(progress_label),
									"Generating %d%% (%d/%d) @ %.1f%s/%s",
									percentage, data->n_current_image, data->n_total_images,
									time_or_speed, unit_part1, unit_part2);
							} else if (data->is_decoding_latents) {
								written = snprintf(progress_label, sizeof(progress_label),
									"Decoding %d%% (%d/%d) @ %.1f%s/%s",
									percentage, data->n_current_latent, data->n_total_images,
									time_or_speed, unit_part1, unit_part2);
							} else if (data->is_hires_fix) {
								written = snprintf(progress_label, sizeof(progress_label),
									"Refining %d%% (%d/%d) @ %.1f%s/%s",
									percentage, data->n_current_hires, data->n_total_images,
									time_or_speed, unit_part1, unit_part2);
							} else if (data->is_upscaling) {
								written = snprintf(progress_label, sizeof(progress_label),
									"Upscaling %d%% (%d/%d) @ %.1f%s/%s",
									percentage, data->n_current_upscale, data->n_total_images,
									time_or_speed, unit_part1, unit_part2);
							}

							if (written > 0) {
								gtk_label_set_text(GTK_LABEL(data->generation_label), progress_label);
							} else {
								gtk_label_set_text(GTK_LABEL(data->generation_label), "Processing...");
								g_printerr("Error: Could not fetch progress from line: %s\n", final_string);
							}
						}
					}
				}
			
				g_free(raw_string);
				g_string_erase(data->stdout_string, 0, end_index);
				continue;
			}
		
			if (!newline_escape && !progress_esc) break;
			
			if (return_escape && newline_escape && return_escape < newline_escape) {
				g_string_erase(data->stdout_string, 0, (return_escape - buf) + 1);
				continue;
			}
			
			break;
		}
		
		g_input_stream_read_async(G_INPUT_STREAM(stream_obj), data->read_buffer, sizeof(data->read_buffer), 
		G_PRIORITY_DEFAULT, NULL, 
		show_progress, user_data);
		
	} else {
		g_input_stream_close(G_INPUT_STREAM(stream_obj), NULL, NULL);
		data->out_pipe_stream = NULL;
		if (data->stdout_string != NULL) {
			g_string_free(data->stdout_string, TRUE);
			data->stdout_string = NULL;
		}
		g_free(data);
		return;
	}
	if (*data->sdpid == 0) {
		return;
	}
}

static void replace_output_metadata(char *result_img_path, GenerationSnapshotData *data, gint64 seed)
{
	PNGMDData *md = png_metadata_new();

	const char *pos_adapters = data->positive_adapters ? data->positive_adapters : "";
	const char *neg_prompt = data->negative_prompt ? data->negative_prompt : "";
	const char *neg_adapters = data->negative_adapters ? data->negative_adapters : "";

	char *pp = g_strdup_printf("%s%s", data->positive_prompt, pos_adapters);
	char *np = g_strdup_printf("%s%s", neg_prompt, neg_adapters);

	png_metadata_add(md, "NP-Pos-Prompt",		pp);
	png_metadata_add(md, "NP-Neg-Prompt",		np);
	png_metadata_add(md, "NP-Checkpoint",		g_strdup(data->checkpoint_filename));
	png_metadata_add(md, "NP-Clip-l",		g_strdup(data->clip_l_filename));
	png_metadata_add(md, "NP-Clip-g",		g_strdup(data->clip_g_filename));
	png_metadata_add(md, "NP-CNet",			g_strdup(data->cnet_filename));
	png_metadata_add(md, "NP-LLM-Vision",		g_strdup(data->llm_vision_filename));
	png_metadata_add(md, "NP-Text-Enc",		g_strdup(data->text_enc_filename));
	png_metadata_add(md, "NP-Tokenizer",		g_strdup(data->tokenizer_filename));
	png_metadata_add(md, "NP-Upscaler",		g_strdup(data->upscaler_filename));
	png_metadata_add(md, "NP-VAE",			g_strdup(data->vae_filename));

	png_metadata_add(md, "NP-CFG-Scale",		ascii_format_double("%.1f", data->cfg_scale_value));
	png_metadata_add(md, "NP-CNet-Str",		ascii_format_double("%.2f", data->cnet_strength_value));
	png_metadata_add(md, "NP-Denoise-Str",		ascii_format_double("%.2f", data->denoise_strength_value));
	png_metadata_add(md, "NP-Flow-Shift",		ascii_format_double("%.1f", data->flow_shift_value));
	png_metadata_add(md, "NP-Hires-Denoise",	ascii_format_double("%.2f", data->hires_denoise_value));
	png_metadata_add(md, "NP-Hires-Scale",		ascii_format_double("%.2f", data->hires_scale_value));

	png_metadata_add(md, "NP-Model-Family",		g_strdup(LIST_MODEL_FAMILIES[data->checkpoint_family_index]));
	png_metadata_add(md, "NP-Batch-Count",		g_strdup_printf("%d", data->batch_count_value));
	png_metadata_add(md, "NP-Clip-Skip",		g_strdup_printf("%d", data->clip_skip_value));
	png_metadata_add(md, "NP-Height",		g_strdup(LIST_RESOLUTIONS_STR[data->height_index]));
	png_metadata_add(md, "NP-Hires-Steps",		g_strdup_printf("%d", data->hires_steps_value));
	png_metadata_add(md, "NP-Hires-Upscaler",	g_strdup(LIST_HIRES_UPSCALERS[data->hires_upscaler_index]));
	png_metadata_add(md, "NP-Sampler",		g_strdup(LIST_SAMPLES[data->sampler_index]));
	png_metadata_add(md, "NP-Scheduler",		g_strdup(LIST_SCHEDULES[data->scheduler_index]));
	png_metadata_add(md, "NP-Steps",		g_strdup_printf("%d", data->step_count_value));
	png_metadata_add(md, "NP-Seed",			g_strdup_printf("%" G_GINT64_FORMAT, seed));
	png_metadata_add(md, "NP-Width",		g_strdup(LIST_RESOLUTIONS_STR[data->width_index]));

	GError *error = NULL;
	if (!png_metadata_save(result_img_path, md, &error)) {
		g_warning("Failed to save PNG metadata: %s", error->message);
		g_clear_error(&error);
	}
	png_metadata_free(md);
}

static char *finalize_output_images(GenerationSnapshotData *data)
{
	if (data->output_path == NULL) return NULL;
	size_t output_path_len = strlen(data->output_path);

	if (data->batch_count_value <= 1) {
		if (check_file_exists(data->output_path, 0) == 1) {
			replace_output_metadata(data->output_path, data, data->seed_value);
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
			replace_output_metadata(last, data, data->seed_value + i);
		}
	}

	g_free(base);
	return last;
}

static void on_subprocess_end(GObject* source_object, GAsyncResult* res, gpointer user_data)
{
	GenerationSnapshotData *data = user_data;
	if (data == NULL) return;
	
	AppStartData *app_data = data->app_data;
	*data->sdpid = 0;
	const char *icon_n = gtk_button_get_icon_name(GTK_BUTTON(data->preview_image_toggle_visibility_btn));
	gboolean is_preview_enabled = g_strcmp0(icon_n, "view-conceal-symbolic") == 0 ? FALSE : TRUE;

	char *result_img_path = finalize_output_images(data);
	
	if (result_img_path != NULL && check_file_exists(result_img_path, 0) == 1) {
		get_png_files(data->preview_image_files);
		
		set_current_image_index(result_img_path + 2,
			data->preview_label_string, data->preview_image_files,
			data->preview_image_index, app_data->total_time);
		
		if (is_preview_enabled && data->preview_image_files->len > 0) {
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), result_img_path);
			show_toast_notification(GTK_OVERLAY(data->main_overlay), "Generation Completed!", TRUE, TRUE);
		} else if (data->preview_image_files->len > 0) {
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), EMPTY_IMG_PATH);
			show_toast_notification(GTK_OVERLAY(data->main_overlay), "Generation Completed!", TRUE, TRUE);
		} else {
			g_printerr("[E] No images in 'outputs' directory.\n");
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), DEFAULT_IMG_PATH);
		}
		
		gtk_label_set_label(GTK_LABEL(data->preview_label), data->preview_label_string->str);
		PreviewImageData *preview_d = g_object_get_data(G_OBJECT(data->preview_image_widget), "preview-data");
		if (preview_d) update_preview_metadata(preview_d);
	} else {
		show_toast_notification(GTK_OVERLAY(data->main_overlay), "Generation Interrupted/Failed!", TRUE, FALSE);
		g_printerr("[E] Image generation ended without producing an image.\n");
		if (is_preview_enabled) {
			if (data->preview_image_files->len < 1) gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), DEFAULT_IMG_PATH);
		} else {
			gtk_picture_set_filename(GTK_PICTURE(data->preview_image_widget), EMPTY_IMG_PATH);
		}
	}
	
	if (gtk_drop_down_get_selected(GTK_DROP_DOWN(data->checkpoint_dd)) == 0) {
		gtk_button_set_label(GTK_BUTTON(data->gen_btn), "Select a checkpoint first.");
	} else {
		gtk_button_set_label(GTK_BUTTON(data->gen_btn), "Add to Queue");
		gtk_widget_set_sensitive(GTK_WIDGET(data->gen_btn), TRUE);
	}
	g_free(result_img_path);
	gtk_widget_set_sensitive(GTK_WIDGET(data->halt_btn), FALSE);
	g_ptr_array_set_size(data->sd_cmd_array, 0);
	
	if (app_data->job_queue != NULL && !g_queue_is_empty(app_data->job_queue)) {
		GenerationSnapshotData *next_job = g_queue_pop_head(app_data->job_queue);
		int queue_size = g_queue_get_length(app_data->job_queue);
		if (queue_size == 0) {
			gtk_widget_set_sensitive(GTK_WIDGET(data->cancel_all_btn), FALSE);
			gtk_widget_set_visible(data->queue_size_label, FALSE);
		} else {
			char *label_text = g_strdup_printf("Queue: %i", queue_size);
			gtk_label_set_text(GTK_LABEL(data->queue_size_label), label_text);
			g_free(label_text);
		}
		generation_snapshot_free(data);
		if (source_object) g_object_unref(source_object);
		start_generation(next_job);
	} else {
		gtk_label_set_text(GTK_LABEL(data->generation_label), "Ready");
		gtk_widget_set_sensitive(GTK_WIDGET(data->cancel_all_btn), FALSE);
		gtk_widget_set_visible(data->queue_size_label, FALSE);
		app_data->is_generating = FALSE;
		generation_snapshot_free(data);
		if (source_object) g_object_unref(source_object);
	}
}

static void start_reading_error(gpointer user_data)
{
	SDProcessErrorData *data = user_data;
	GDataInputStream *data_err_stream = data->err_pipe_stream;
	g_data_input_stream_read_line_async(
		data_err_stream,
		G_PRIORITY_DEFAULT,
		NULL,
		handle_stderr,
		user_data
	);
}

static void start_reading_output(gpointer user_data)
{
	SDProcessOutputData *data = user_data;
	GInputStream *stdout_stream = data->out_pipe_stream;
	g_input_stream_read_async(
		stdout_stream,
		data->read_buffer,
		sizeof(data->read_buffer),
		G_PRIORITY_DEFAULT,
		NULL,
		show_progress,
		user_data
	);
}

static void start_generation(gpointer user_data)
{
	GenerationSnapshotData *data = user_data;
	if (data == NULL) {
		g_printerr("[E] Data used to generate the images is corrupted.\nTry restarting the app or deleting the \".cache\" folder.");
		return;
	}
	gtk_label_set_text(GTK_LABEL(data->generation_label), "Loading Files...");
	gtk_widget_set_sensitive(GTK_WIDGET(data->halt_btn), TRUE);

	if (!gen_sd_string(data)) {
		on_subprocess_end(NULL, NULL, user_data);
		return;
	}

	GSubprocessFlags sd_flags = G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE;
	GError *error = NULL;

	GSubprocess* sd_process = g_subprocess_newv((const gchar * const *)data->sd_cmd_array->pdata, sd_flags, &error);

	if (sd_process == NULL) {
		g_print("Error spawning process: %s\n", error ? error->message : "Unknown error");
		g_clear_error(&error);
		
		show_simple_message(data->win,
		"Error spawning process",
		"Error spawning the sd.cpp process;\nlook at the terminal log for details.", 1);
		
		on_subprocess_end(NULL, NULL, user_data);
	} else {
		data->app_data->total_time = 0;
		const gchar* sd_pid = g_subprocess_get_identifier(sd_process);
		char *endptr;
		int npid = strtol(sd_pid, &endptr, 10);

		if (*endptr == '\0') {
			*data->sdpid = npid;
		} else {
			*data->sdpid = 0;
		}
		
		printf("Binary launched in subprocess: %d\n", *data->sdpid);

		GInputStream *stdout_stream = g_subprocess_get_stdout_pipe(sd_process);
		GInputStream *stderr_stream = g_subprocess_get_stderr_pipe(sd_process);

		GDataInputStream *data_err_stream = g_data_input_stream_new(stderr_stream);
		
		g_data_input_stream_set_newline_type (data_err_stream, G_DATA_STREAM_NEWLINE_TYPE_LF);
		
		SDProcessOutputData *output_d = g_new0 (SDProcessOutputData, 1);
		output_d->is_img2img_encoding = 0;
		output_d->img2img_enc_completed = 0;
		output_d->is_generating_latent = 0;
		output_d->n_current_image = 0;
		output_d->n_total_images = 0;
		output_d->gen_latent_completed = 0;
		output_d->is_decoding_latents = 0;
		output_d->n_current_latent = 0;
		output_d->dec_latents_completed = 0;
		output_d->n_current_hires = 0;
		output_d->is_hires_fix = 0;
		output_d->is_upscaling = 0;
		output_d->n_current_upscale = 0;
		output_d->verbose_bool = &data->app_data->verbose_bool;
		output_d->total_time = &data->app_data->total_time;
		output_d->sdpid = data->sdpid;
		output_d->generation_label = data->generation_label;
		output_d->button = data->gen_btn;
		output_d->win = data->win;
		output_d->out_pipe_stream = stdout_stream;
		output_d->stdout_string = g_string_new("");
		
		SDProcessErrorData *error_d = g_new0 (SDProcessErrorData, 1);
		error_d->verbose_bool = &data->app_data->verbose_bool;
		error_d->win = data->win;
		error_d->sdpid = data->sdpid;
		error_d->err_pipe_stream = data_err_stream;

		GCancellable* cnlb = g_cancellable_new ();

		start_reading_output(output_d);
		start_reading_error(error_d);
		g_subprocess_wait_async(sd_process, cnlb, on_subprocess_end, user_data);
		g_object_unref(cnlb);
	}
}

void prepare_gen_data(GtkWidget *gen_btn, gpointer user_data)
{
	GenerationData *data = user_data;
	AppStartData *app_data = data->app_data;

	if (data == NULL || app_data == NULL) {
		g_printerr("[E] Data used to generate the images is corrupted.\nTry restarting the app or deleting the \".cache\" folder.");
		return;
	}

	char *ckpt_str = get_dd_selected_strdup(GTK_DROP_DOWN(data->checkpoint_dd), "None");

	if (strcmp(ckpt_str, "None") == 0) {
		g_free(ckpt_str);
		g_warning("[W] No base model selected; generation cannot proceed\n");
		show_simple_message(data->win,
			"No base model selected",
			"No base model selected; generation cannot proceed!", 1
		);
		return;
	}
	
	GenerationSnapshotData *snapshot_data = g_new0 (GenerationSnapshotData, 1);
	
	snapshot_data->img2img_file_path = g_strdup(app_data->img2img_file_path->str);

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

	GtkTextBuffer *detector_pos_tb = data->detector_pos_p;
	GtkTextIter dpsi;
	GtkTextIter dpei;
	gtk_text_buffer_get_bounds (detector_pos_tb, &dpsi, &dpei);
	snapshot_data->detector_positive_prompt = gtk_text_buffer_get_text(detector_pos_tb, &dpsi, &dpei, FALSE);

	GtkTextBuffer *detector_neg_tb = data->detector_neg_p;
	GtkTextIter dnsi;
	GtkTextIter dnei;
	gtk_text_buffer_get_bounds (detector_neg_tb, &dnsi, &dnei);
	snapshot_data->detector_negative_prompt = gtk_text_buffer_get_text(detector_neg_tb, &dnsi, &dnei, FALSE);

	char *pos_adapters = NULL, *neg_adapters = NULL;
	get_adapters_strings(data->box_model_adapters_cards, &pos_adapters, &neg_adapters);

	snapshot_data->positive_adapters = pos_adapters;
	snapshot_data->negative_adapters = neg_adapters;
	
	GtkTextBuffer *pos_tb = data->pos_p;
	GtkTextIter psi;
	GtkTextIter pei;
	gtk_text_buffer_get_bounds (pos_tb, &psi, &pei);
	snapshot_data->positive_prompt = gtk_text_buffer_get_text(pos_tb, &psi, &pei, FALSE);

	GtkTextBuffer *neg_tb = data->neg_p;
	GtkTextIter nsi;
	GtkTextIter nei;
	gtk_text_buffer_get_bounds (neg_tb, &nsi, &nei);
	snapshot_data->negative_prompt = gtk_text_buffer_get_text(neg_tb, &nsi, &nei, FALSE);

	snapshot_data->checkpoint_dd = data->checkpoint_dd;

	snapshot_data->checkpoint_filename = ckpt_str;

	snapshot_data->checkpoint_family_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->checkpoint_family_dd));

	snapshot_data->detector_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->detector_dd), "None");

	snapshot_data->vae_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->vae_dd), "None");

	snapshot_data->cnet_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->cnet_dd), "None");

	snapshot_data->upscaler_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->upscaler_dd), "None");

	snapshot_data->clip_l_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->clip_l_dd), "None");

	snapshot_data->clip_g_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->clip_g_dd), "None");

	snapshot_data->text_enc_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->text_enc_dd), "None");

	snapshot_data->llm_vision_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->llm_vision_dd), "None");

	snapshot_data->tokenizer_filename = get_dd_selected_strdup(GTK_DROP_DOWN(data->tokenizer_dd), "None");

	snapshot_data->hires_upscaler_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->hires_upscaler_dd));
	snapshot_data->detector_confidence_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->detector_confidence_spin));
	snapshot_data->detector_denoise_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->detector_denoise_spin));
	snapshot_data->detector_inpaint_padding_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_inpaint_padding_spin));
	snapshot_data->detector_inpaint_size_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_inpaint_size_spin));
	snapshot_data->detector_input_size_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_input_size_spin));
	snapshot_data->detector_mask_blur_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->detector_mask_blur_spin));
	snapshot_data->hires_scale_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->hires_scale_spin));
	snapshot_data->hires_steps_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->hires_steps_spin));
	snapshot_data->hires_denoise_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->hires_denoise_spin));
	snapshot_data->width_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->width_dd));
	snapshot_data->height_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->height_dd));
	snapshot_data->step_count_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->steps_spin));
	snapshot_data->batch_count_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->batch_count_spin));
	snapshot_data->sampler_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->sampler_dd));
	snapshot_data->scheduler_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->scheduler_dd));
	snapshot_data->cfg_scale_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->cfg_spin));
	snapshot_data->denoise_strength_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->denoise_spin));
	snapshot_data->flow_shift_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->flow_shift_spin));

	GtkEditable *seed_entry_editable = gtk_editable_get_delegate(GTK_EDITABLE(data->seed_entry));

	gint64 seed_value;
	gboolean is_seed_random = seed_entry_get_value(seed_entry_editable, &seed_value);
	snapshot_data->seed_value = seed_value;
	snapshot_data->is_seed_random = is_seed_random;

	snapshot_data->clip_skip_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->clip_skip_spin));
	snapshot_data->upscale_passes_value = gtk_spin_button_get_value_as_int(GTK_SPIN_BUTTON(data->upscale_passes_spin));
	snapshot_data->cnet_strength_value = gtk_spin_button_get_value(GTK_SPIN_BUTTON(data->cnet_strength_spin));
	snapshot_data->vae_tiling_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->vae_tiling_dd));
	snapshot_data->flash_attn_value = app_data->flash_attn_value;
	
	snapshot_data->model_runtime_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->model_runtime_backend_dd));
	snapshot_data->model_param_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->model_parameter_backend_dd));
	snapshot_data->te_runtime_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->te_runtime_backend_dd));
	snapshot_data->te_param_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->te_parameter_backend_dd));
	snapshot_data->vae_runtime_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->vae_runtime_backend_dd));
	snapshot_data->vae_param_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->vae_parameter_backend_dd));
	snapshot_data->cnet_runtime_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->cnet_runtime_backend_dd));
	snapshot_data->cnet_param_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->cnet_parameter_backend_dd));
	snapshot_data->upscaler_runtime_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->upscaler_runtime_backend_dd));
	snapshot_data->upscaler_param_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->upscaler_parameter_backend_dd));
	snapshot_data->detector_runtime_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->detector_runtime_backend_dd));
	snapshot_data->detector_param_backend_index = (int)gtk_drop_down_get_selected(GTK_DROP_DOWN(data->detector_parameter_backend_dd));
	
	snapshot_data->sdpid = &app_data->sdpid;
	snapshot_data->preview_image_index = &app_data->preview_image_index;
	snapshot_data->preview_label_string = app_data->preview_label_string;
	snapshot_data->preview_image_files = app_data->preview_image_files;
	snapshot_data->sd_cmd_array = app_data->sd_cmd_array;
	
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
	
	g_queue_push_tail(app_data->job_queue, snapshot_data);
	
	if (!app_data->is_generating) {
		app_data->is_generating = TRUE;
		gtk_widget_set_visible(data->queue_size_label, FALSE);
		GenerationSnapshotData *next_job = g_queue_pop_head(app_data->job_queue);
		start_generation(next_job);
	} else {
		int queue_size = g_queue_get_length(app_data->job_queue);
		char *label_text = g_strdup_printf("Queue: %i", queue_size);
		gtk_label_set_text(GTK_LABEL(data->queue_size_label), label_text);
		g_free(label_text);
		gtk_widget_set_visible(data->queue_size_label, TRUE);
		gtk_widget_set_sensitive(GTK_WIDGET(data->cancel_all_btn), TRUE);
	}
}
