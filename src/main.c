#include <dirent.h>
#include <gtk/gtk.h>
#include <locale.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include "constants.h"
#include "custom_widgets.h"
#include "favorites.h"
#include "file_utils.h"
#include "generate_cb.h"
#include "handle_cache.h"
#include "mask_utils.h"
#include "model_adapters.h"
#include "png_utils.h"
#include "preview_gallery.h"
#include "spell_check.h"
#include "str_utils.h"
#include "structs.h"
#include "toast_notification.h"
#include "widgets_cb.h"

static void
app_activate (GApplication *app, gpointer user_data)
{
	// This fixes locale-dependent decimal separators.
	setlocale(LC_ALL, "");
	setlocale(LC_NUMERIC, "C");

	AppStartData *app_data = user_data;
	load_cache(user_data);
	load_prefs_cache(user_data);
	set_toast_sound_enabled(app_data->sound_bool == ENABLED_OPT);
	
	PreviewImageData *preview_d;
	preview_d = g_new0 (PreviewImageData, 1);
	
	preview_d->img_index_string = app_data->preview_label_string;
	preview_d->image_files = app_data->preview_image_files;
	preview_d->current_image_index = &app_data->preview_image_index;

	// Start spell checker
	SpellDict *spell_dict = spell_dict_new("resources/dictionary.txt");

	//Defining GTK Widgets
	GtkWidget *win;

	GFile *css_file;
	GtkCssProvider *css_provider;
	
	GtkWidget *titlebar;

	GtkWidget *main_overlay;

	GtkWidget *paned;
	
	GtkWidget *box_left;
	
	GtkWidget *properties_scrollable;

	GtkWidget *box_properties;
	GtkWidget *info_btn, *donate_btn, *reload_btn, *reset_default_btn, *load_from_img_btn, *show_favorites_btn, *toggle_sound_btn;

	GtkWidget *img2img_visibility_toggle_btn;
	GtkWidget *box_img2img, *box_img2img_inner, *box_img2img_top_buttons, *box_preview_img2img, *box_img2img_bottom_buttons;
	GtkWidget *load_img2img_btn, *kontext_check, *clear_img2img_btn;
	GtkWidget *overlay_img2img, *preview_img2img;
	GtkWidget *detector_separator;
	GtkWidget *detector_info_btn;

	GtkWidget *box_detector_prompts;
	GtkWidget *detector_pp_visibility_toggle_btn;
	GtkWidget *detector_pos_scr;
	GtkWidget *detector_pos_tv;
	GtkTextBuffer *detector_pos_tb;

	GtkWidget *detector_np_visibility_toggle_btn;
	GtkWidget *detector_neg_scr;
	GtkWidget *detector_neg_tv;
	GtkTextBuffer *detector_neg_tb;

	GtkWidget *box_detector_widgets;	
	GtkWidget *detector_dd, *detector_check;
	GtkWidget *box_detector_buttons, *box_detector_buttons_col1, *box_detector_buttons_col2;
	GtkWidget *detector_confidence_lab, *detector_mask_blur_lab, *detector_denoise_lab;
	GtkWidget *detector_inpaint_padding_lab, *detector_inpaint_size_lab, *detector_input_size_lab;
	GtkWidget *detector_confidence_spin, *detector_mask_blur_spin, *detector_denoise_spin;
	GtkWidget *detector_inpaint_padding_spin, *detector_inpaint_size_spin, *detector_input_size_spin;

	GtkWidget *mask_inpainting_separator;
	GtkWidget *mask_inpainting_lab;
	GtkWidget *mask_img2img_btn, *clear_mask_btn, *inpaint_check;

	GtkWidget *box_prompts ,*box_pos_prompt, *box_neg_prompt;
	
	GtkWidget *pp_visibility_toggle_btn;
	GtkWidget *pos_scr;
	GtkWidget *pos_tv;
	GtkTextBuffer *pos_tb;

	GtkWidget *np_visibility_toggle_btn;
	GtkWidget *neg_scr;
	GtkWidget *neg_tv;
	GtkTextBuffer *neg_tb;

	GtkWidget *box_checkpoint;
	GtkWidget *generate_btn;
	GtkWidget *checkpoint_lab, *checkpoint_dd;
	GtkWidget *checkpoint_family_lab, *checkpoint_family_dd;

	GtkWidget *model_adapters_visibility_toggle_btn;
	GtkWidget *box_model_adapters, *box_model_adapters_inner, *box_model_adapters_cards;
	GtkWidget *lora_lab;
	GtkWidget *box_lora_widgets;
	GtkWidget *lora_dd;
	GtkWidget *lora_triggers_btn;
	GtkWidget *embedding_lab, *embedding_dd;
	GtkWidget *adapters_separator;

	GtkWidget *addons_visibility_toggle_btn;
	GtkWidget *box_addons, *box_addons_inner;
	GtkWidget *vae_lab, *vae_dd;
	GtkWidget *cnet_lab, *cnet_dd;
	GtkWidget *upscaler_lab, *upscaler_dd;
	GtkWidget *clip_l_lab, *clip_l_dd;
	GtkWidget *clip_g_lab, *clip_g_dd;
	GtkWidget *box_text_encoder, *box_text_encoder_buttons, *text_enc_lab, *text_enc_dd, *llm_check;
	GtkWidget *llm_vision_lab, *llm_vision_dd, *tokenizer_lab, *tokenizer_dd;
	
	GtkWidget *box_params;
	GtkWidget *box_params_row1, *box_params_row1_col1, *box_params_row1_col2;
	GtkWidget *box_params_row2, *box_params_row2_col1, *box_params_row2_col2;
	GtkWidget *box_params_row3, *box_params_row3_col1, *box_params_row3_col2;
	GtkWidget *box_params_row4, *box_params_row4_col1, *box_params_row4_col2;
	GtkWidget *box_params_row5;
	GtkWidget *box_params_row6, *box_params_row6_col1, *box_params_row6_col2;
	GtkWidget *box_params_row7, *box_params_row7_col1, *box_params_row7_col2;

	GtkGesture *gesture_width_dd;
	GtkWidget *width_lab, *width_dd;
	GtkGesture *gesture_height_dd;
	GtkWidget *height_lab, *height_dd;
	GtkWidget *steps_lab, *steps_spin;
	GtkWidget *batch_count_lab, *batch_count_spin;
	GtkWidget *sampler_lab, *sampler_dd;
	GtkWidget *scheduler_lab, *scheduler_dd;
	GtkWidget *cfg_lab, *cfg_spin;
	GtkWidget *denoise_lab, *denoise_spin;
	GtkWidget *seed_lab, *seed_entry;
	GtkWidget *clip_skip_lab, *clip_skip_spin;
	GtkWidget *upscale_passes_str_lab, *upscale_passes_spin;
	GtkWidget *cnet_strength_lab, *cnet_strength_spin;
	GtkWidget *flow_shift_lab, *flow_shift_spin;
	
	GtkWidget *box_hires;
	GtkWidget *box_hires_col1, *box_hires_col2;
	GtkWidget *hires_upscaler_lab, *hires_upscaler_dd;
	GtkWidget *hires_scale_lab, *hires_scale_spin;
	GtkWidget *hires_steps_lab, *hires_steps_spin;
	GtkWidget *hires_denoise_lab, *hires_denoise_spin;
	
	GtkWidget *extra_opts_visibility_toggle_btn, *box_extra_opts, *box_extra_opts_inner, *box_extra_opts_row1, *box_extra_opts_col1, *box_extra_opts_col2;

	GtkWidget *model_args_separator;
	GtkWidget *model_args_lab;
	GtkWidget *chroma_dit_mask_check, *qwen_zero_cond_t_check, *qwen_2_turbo_sigma_preset_check;
	
	GtkWidget *fa_separator;
	GtkWidget *fa_toggle_lab;
	GtkWidget *box_fa_toggle;
	GtkWidget *fa_auto_btn, *fa_diffusion_btn, *fa_full_btn;

	GtkWidget *lora_mode_separator;
	GtkWidget *lora_mode_toggle_lab;
	GtkWidget *box_lora_mode_toggle;
	GtkWidget *lora_mode_auto_btn, *lora_mode_merge_btn, *lora_mode_forward_btn;

	GtkWidget *miscellaneous_lab, *mmap_check, *taesd_check, *update_cache_check, *verbose_check, *apply_lora_to_te_check;
	
	GtkWidget *vae_tiling_separator;
	GtkWidget *vae_tiling_lab;
	GtkWidget *vae_tiling_dd;
	
	GtkWidget *backends_separator;
	GtkWidget *backend_info_btn;
	GtkWidget *box_backends;
	
	GtkWidget *model_backend_lab;
	GtkWidget *box_model_backend, *box_model_backend_col1, *box_model_backend_col2;
	GtkWidget *model_runtime_backend_lab, *model_parameter_backend_lab;
	GtkWidget *model_runtime_backend_dd, *model_parameter_backend_dd;
	
	GtkWidget *te_backend_separator;
	GtkWidget *te_backend_lab;
	GtkWidget *box_te_backend, *box_te_backend_col1, *box_te_backend_col2;
	GtkWidget *te_runtime_backend_lab, *te_parameter_backend_lab;
	GtkWidget *te_runtime_backend_dd, *te_parameter_backend_dd;
	
	GtkWidget *vae_backend_separator;
	GtkWidget *vae_backend_lab;
	GtkWidget *box_vae_backend, *box_vae_backend_col1, *box_vae_backend_col2;
	GtkWidget *vae_runtime_backend_lab, *vae_parameter_backend_lab;
	GtkWidget *vae_runtime_backend_dd, *vae_parameter_backend_dd;
	
	GtkWidget *cnet_backend_separator;
	GtkWidget *cnet_backend_lab;
	GtkWidget *box_cnet_backend, *box_cnet_backend_col1, *box_cnet_backend_col2;
	GtkWidget *cnet_runtime_backend_lab, *cnet_parameter_backend_lab;
	GtkWidget *cnet_runtime_backend_dd, *cnet_parameter_backend_dd;
	
	GtkWidget *upscaler_backend_separator;
	GtkWidget *upscaler_backend_lab;
	GtkWidget *box_upscaler_backend, *box_upscaler_backend_col1, *box_upscaler_backend_col2;
	GtkWidget *upscaler_runtime_backend_lab, *upscaler_parameter_backend_lab;
	GtkWidget *upscaler_runtime_backend_dd, *upscaler_parameter_backend_dd;
	
	GtkWidget *detector_backend_separator;
	GtkWidget *detector_backend_lab;
	GtkWidget *box_detector_backend, *box_detector_backend_col1, *box_detector_backend_col2;
	GtkWidget *detector_runtime_backend_lab, *detector_parameter_backend_lab;
	GtkWidget *detector_runtime_backend_dd, *detector_parameter_backend_dd;

	GtkWidget *box_generation;
	GtkWidget *box_status, *generation_label, *queue_size_label;
	GtkWidget *box_stop_buttons, *sd_halt_btn, *cancel_all_btn;

	GtkWidget *box_right, *boxr_img, *boxr_img_overlay, *boxr_bottom_bar, *boxr_bottom_left_box, *boxr_bottom_right_box;
	GtkWidget *preview_img;
	GtkWidget *preview_info_overlay_box, *preview_info_btn, *preview_info_revealer, *preview_info_box;
	GtkWidget *preview_info_load_btn, *preview_info_scr, *preview_info_list_box;
	GtkWidget *preview_gallery_revealer;
	GtkWidget *prev_img_button, *img_index_label, *next_img_button, *gallery_img_button;
	GtkWidget *copy_info_to_clipboard_btn;
	GtkWidget *copy_opts_popover, *copy_opts_box;
	GtkWidget *copy_all_info_btn, *copy_pp_btn, *copy_np_btn;
	GtkWidget *load_from_current_btn, *set_img2img_from_preview_btn, *add_favorite_btn, *hide_img_btn, *to_trash_btn;

	GtkGesture *preview_img_click;
	GtkEventController *preview_box_scroll;
	GtkEventController *preview_info_scroll;
	GtkEventController *main_win_key_press;
	GtkEventController *preview_box_hover;
	
	PreviewBoxScrollData *preview_box_scroll_d;
	PreviewBoxHoverData *preview_box_hover_d;
	ReloadDropDownData *reload_d;
	ResetCbData *reset_d;
	SwapDimensionsData *swap_dimensions_d;
	CancelAllData *cancel_all_d;
	GenerationData *gen_d;
	ManageTriggersData *manage_triggers_d;
	LoadPNGData *load_png_info_d;
	LoadImg2ImgData *load_img2img_file_d;
	LoadImg2ImgFromPreviewData *load_img2img_from_preview_d;
	//End defining GTK Widgets;

	win = gtk_application_window_new (GTK_APPLICATION (app));
	gtk_window_set_title (GTK_WINDOW (win), "Neural Pixel");
	gtk_window_set_default_size (GTK_WINDOW (win), 900, 800);
	
	//Load css file 
	css_provider = gtk_css_provider_new ();
	css_file = g_file_new_for_path("resources/styles.css");
	gtk_css_provider_load_from_file (css_provider, css_file);
	gtk_style_context_add_provider_for_display (gtk_widget_get_display (win), GTK_STYLE_PROVIDER (css_provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
	
	g_object_unref(css_file);
	g_object_unref(css_provider);
	
	titlebar = gtk_header_bar_new ();
	gtk_widget_add_css_class(titlebar, "titlebar");
	gtk_window_set_titlebar (GTK_WINDOW (win), titlebar);
	
	//Main container
	paned = gtk_paned_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(paned, "custom_paned");

	// Main overlay
	main_overlay = gtk_overlay_new();
	gtk_overlay_set_child(GTK_OVERLAY(main_overlay), paned);
	gtk_window_set_child(GTK_WINDOW(win), main_overlay);
	
	//Set Box Left and Right
	box_left = gtk_box_new (GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_widget_set_vexpand(box_left, TRUE);
	gtk_widget_add_css_class(box_left, "left_box");

	box_right = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_add_css_class(box_right, "right_box");

	gtk_paned_set_start_child(GTK_PANED(paned), box_left);
	gtk_paned_set_resize_start_child(GTK_PANED(paned), TRUE);
	gtk_paned_set_shrink_start_child(GTK_PANED(paned), FALSE);
	gtk_paned_set_end_child(GTK_PANED(paned), box_right);
	gtk_paned_set_resize_end_child(GTK_PANED(paned), TRUE);
	gtk_paned_set_shrink_end_child(GTK_PANED(paned), FALSE);
	gtk_paned_set_wide_handle(GTK_PANED(paned), TRUE);
	gtk_paned_set_position(GTK_PANED(paned), 520);
	
	info_btn = gtk_button_new_from_icon_name ("dialog-information-symbolic");
	gtk_widget_add_css_class(info_btn, "custom_btn_title");
	gtk_widget_set_tooltip_text(GTK_WIDGET(info_btn),
	"About Neural Pixel.");

	donate_btn = gtk_button_new_from_icon_name ("emblem-favorite-symbolic");
	gtk_widget_add_css_class(donate_btn, "custom_btn_title");
	g_signal_connect(donate_btn, "clicked", G_CALLBACK (donate_btn_callback), NULL);
	gtk_widget_set_tooltip_text(GTK_WIDGET(donate_btn), "Support the project.");
	
	reload_btn = gtk_button_new_from_icon_name ("view-refresh-symbolic");
	gtk_widget_add_css_class(reload_btn, "custom_btn_title");
	gtk_widget_set_tooltip_text(GTK_WIDGET(reload_btn),
	"Detect newly added files (models, LoRAs, embeddings, etc.) and refresh all available file lists.");
	
	reset_default_btn = gtk_button_new_from_icon_name ("document-revert-symbolic");
	gtk_widget_add_css_class(reset_default_btn, "custom_btn_title");
	gtk_widget_set_tooltip_text(GTK_WIDGET(reset_default_btn),
	"Reset all settings to their default values.");
	
	load_from_img_btn = gtk_button_new_from_icon_name ("insert-image-symbolic");
	gtk_widget_add_css_class(load_from_img_btn, "custom_btn_title");
	gtk_widget_set_tooltip_text(GTK_WIDGET(load_from_img_btn),
	"Load the prompt, model, sampler settings, and other parameters\nfrom the embedded metadata of the selected image file.");

	show_favorites_btn = gtk_button_new_from_icon_name ("starred-symbolic");
	gtk_widget_add_css_class(show_favorites_btn, "custom_btn_title");
	gtk_widget_set_tooltip_text(GTK_WIDGET(show_favorites_btn),
	"Favorites Manager.");

	toggle_sound_btn = gtk_button_new_from_icon_name (app_data->sound_bool == ENABLED_OPT ? "audio-volume-high-symbolic" : "audio-volume-muted-symbolic");
	gtk_widget_add_css_class(toggle_sound_btn, "custom_btn_title");
	gtk_widget_set_tooltip_text(GTK_WIDGET(toggle_sound_btn), "Toggle notification sounds.");
	g_signal_connect(toggle_sound_btn, "clicked", G_CALLBACK (toggle_sound_btn_cb), app_data);
	
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), info_btn);
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), donate_btn);
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), reload_btn);
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), reset_default_btn);
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), load_from_img_btn);
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), show_favorites_btn);
	gtk_header_bar_pack_start ( GTK_HEADER_BAR (titlebar), toggle_sound_btn);
	
	//Properties Scrollable
	properties_scrollable = gtk_scrolled_window_new();
	gtk_widget_set_vexpand(properties_scrollable, TRUE);
	gtk_widget_set_hexpand(properties_scrollable, TRUE);
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW (properties_scrollable), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_scrolled_window_set_placement(GTK_SCROLLED_WINDOW (properties_scrollable), GTK_CORNER_BOTTOM_RIGHT);
	gtk_box_append (GTK_BOX (box_left), properties_scrollable);
	
	// Set Properties Box
	box_properties = gtk_box_new (GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_widget_set_hexpand (box_properties, TRUE);
	gtk_widget_set_margin_bottom (box_properties, MEDIUM_SPACING);
	gtk_widget_set_margin_end (box_properties, LARGE_SPACING);
	gtk_widget_set_margin_start (box_properties, LARGE_SPACING);
	gtk_widget_set_margin_top (box_properties, MEDIUM_SPACING);
	gtk_widget_add_css_class(box_properties, "left_box");
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW (properties_scrollable), box_properties);
	
	// Scrolled Window Viewport
	GtkWidget *prop_scroll_vp = gtk_scrolled_window_get_child(GTK_SCROLLED_WINDOW(properties_scrollable));
	if (GTK_IS_VIEWPORT(prop_scroll_vp)) {
		gtk_viewport_set_scroll_to_focus(GTK_VIEWPORT(prop_scroll_vp), FALSE);
	}

	//Set IMG2IMG Widgets
	box_img2img = gtk_box_new (GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_widget_add_css_class(box_img2img, "inner_box");
	gtk_box_set_homogeneous (GTK_BOX (box_img2img), FALSE);

	box_img2img_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);

	img2img_visibility_toggle_btn = gen_visibility_toggle_button("Image to Image", "param_label", box_img2img_inner, "img2img_expanded_bool", &app_data->img2img_expanded_bool);
	gtk_box_append (GTK_BOX (box_img2img), img2img_visibility_toggle_btn);

	gtk_box_append (GTK_BOX (box_img2img), box_img2img_inner);
	gtk_box_append (GTK_BOX (box_properties), box_img2img);
	
	box_img2img_top_buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_img2img_top_buttons), FALSE);
	gtk_widget_set_margin_end (box_img2img_top_buttons, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_img2img_top_buttons, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_img2img_inner), box_img2img_top_buttons);
	
	load_img2img_btn = gtk_button_new_with_label ("Choose Image");
	gtk_widget_set_hexpand (load_img2img_btn, TRUE);
	gtk_widget_add_css_class(load_img2img_btn, "custom_btn");
	gtk_widget_set_tooltip_text(GTK_WIDGET(load_img2img_btn),
	"Select the source image that will be used for img2img, Flux Kontext, or ControlNet processing.");
	gtk_box_append (GTK_BOX (box_img2img_top_buttons), load_img2img_btn);
	
	clear_img2img_btn = gtk_button_new_from_icon_name ("edit-delete-symbolic");
	gtk_widget_add_css_class(clear_img2img_btn, "custom_btn");
	gtk_widget_set_tooltip_text(GTK_WIDGET(clear_img2img_btn),
	"Clear the source image to stop using it as a template.");
	gtk_box_append (GTK_BOX (box_img2img_top_buttons), clear_img2img_btn);
	
	kontext_check = gtk_check_button_new_with_label("Kontext");
	gtk_widget_add_css_class(kontext_check, "custom_check");
	gtk_check_button_set_active(GTK_CHECK_BUTTON(kontext_check), app_data->kontext_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(kontext_check), "Enables Flux-Kontext for superior structural adherence to your reference image.\nEnsure you are using a compatible Kontext checkpoint.");
	gtk_box_append (GTK_BOX (box_img2img_top_buttons), kontext_check);
	
	box_preview_img2img = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_add_css_class(box_preview_img2img, "img_preview_box");
	gtk_widget_set_margin_end (box_preview_img2img, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_preview_img2img, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (box_preview_img2img, LARGE_SPACING);
	gtk_widget_set_hexpand (box_preview_img2img, FALSE);
	gtk_widget_set_vexpand (box_preview_img2img, FALSE);
	gtk_box_append (GTK_BOX (box_img2img_inner), box_preview_img2img);
	
	overlay_img2img = gtk_overlay_new();
	
	preview_img2img = gtk_picture_new_for_filename(EMPTY_IMG_PATH);
	gtk_widget_set_valign(preview_img2img, GTK_ALIGN_CENTER);
	gtk_widget_set_halign(preview_img2img, GTK_ALIGN_CENTER);
	gtk_picture_set_content_fit(GTK_PICTURE(preview_img2img), GTK_CONTENT_FIT_CONTAIN);
	gtk_picture_set_can_shrink(GTK_PICTURE(preview_img2img), TRUE);
	gtk_widget_set_size_request(preview_img2img, -1, 460);
	
	gtk_overlay_set_child(GTK_OVERLAY(overlay_img2img), preview_img2img);
	gtk_box_append (GTK_BOX (box_preview_img2img), overlay_img2img);
	
	// Set ADetailer/Detector Widgets

	detector_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(detector_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_img2img_inner), detector_separator);
	
	detector_info_btn = gtk_button_new_with_label ("ADetailer ⓘ");
	gtk_widget_add_css_class(detector_info_btn, "label_btn");
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_info_btn), "Click for more info about ADetailer.");
	gtk_widget_set_hexpand (detector_info_btn, FALSE);
	gtk_widget_set_halign(detector_info_btn, GTK_ALIGN_CENTER);
	gtk_widget_set_margin_bottom (detector_info_btn, MEDIUM_SPACING);
	g_signal_connect (detector_info_btn, "clicked", G_CALLBACK (show_detector_message), win);
	gtk_box_append (GTK_BOX (box_img2img_inner), detector_info_btn);

	// Detector Prompt Widgets
	box_detector_prompts = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_set_size_request(box_detector_prompts, 420, -1);
	gtk_widget_set_margin_bottom (box_detector_prompts, LARGE_SPACING);
	gtk_widget_set_hexpand (box_detector_prompts, TRUE);
	gtk_box_append (GTK_BOX (box_img2img_inner), box_detector_prompts);

	// Detector Positive Prompt Widgets
	detector_pos_scr = gtk_scrolled_window_new ();
	gtk_widget_set_size_request(detector_pos_scr, -1, 250);
	gtk_widget_set_margin_end (detector_pos_scr, MEDIUM_SPACING);
	gtk_widget_set_margin_start (detector_pos_scr, MEDIUM_SPACING);
	
	detector_pos_tv = gtk_text_view_new ();
	gtk_widget_add_css_class(detector_pos_tv, "custom_entry");
	detector_pos_tb = gtk_text_view_get_buffer (GTK_TEXT_VIEW (detector_pos_tv));
	
	gtk_widget_set_hexpand (detector_pos_tv, TRUE);
	gtk_widget_set_vexpand (detector_pos_tv, TRUE);
	gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (detector_pos_tv), GTK_WRAP_WORD_CHAR);

	if (spell_dict != NULL) {
		tv_enable_spell_check(GTK_TEXT_VIEW(detector_pos_tv), spell_dict);
	}
	
	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (detector_pos_scr), detector_pos_tv);

	detector_pp_visibility_toggle_btn = gen_visibility_toggle_button("ADetailer Positive Prompt (Optional)", "pos_prompt_label", detector_pos_scr, "detector_pos_expanded_bool", &app_data->detector_pos_expanded_bool);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_pp_visibility_toggle_btn),
		"Leave empty to reuse the main prompt and active adapters.");
	gtk_widget_set_margin_end (detector_pp_visibility_toggle_btn, MEDIUM_SPACING);
	gtk_widget_set_margin_start (detector_pp_visibility_toggle_btn, MEDIUM_SPACING);

	gtk_box_append (GTK_BOX (box_detector_prompts), detector_pp_visibility_toggle_btn);
	gtk_box_append (GTK_BOX (box_detector_prompts), detector_pos_scr);

	// Detector Negative Prompt Widgets
	detector_neg_scr = gtk_scrolled_window_new ();
	gtk_widget_set_size_request(detector_neg_scr, -1, 250);
	gtk_widget_set_margin_end (detector_neg_scr, MEDIUM_SPACING);
	gtk_widget_set_margin_start (detector_neg_scr, MEDIUM_SPACING);

	detector_neg_tv = gtk_text_view_new ();
	gtk_widget_add_css_class(detector_neg_tv, "custom_entry");
	detector_neg_tb = gtk_text_view_get_buffer (GTK_TEXT_VIEW (detector_neg_tv));
	
	gtk_widget_set_hexpand (detector_neg_tv, TRUE);
	gtk_widget_set_vexpand (detector_neg_tv, TRUE);
	gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (detector_neg_tv), GTK_WRAP_WORD_CHAR);

	if (spell_dict != NULL) {
		tv_enable_spell_check(GTK_TEXT_VIEW(detector_neg_tv), spell_dict);
	}

	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (detector_neg_scr), detector_neg_tv);

	detector_np_visibility_toggle_btn = gen_visibility_toggle_button("ADetailer Negative Prompt (Optional)", "neg_prompt_label", detector_neg_scr, "detector_neg_expanded_bool", &app_data->detector_neg_expanded_bool);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_np_visibility_toggle_btn),
		"Leave empty to reuse the main prompt and active adapters.");
	gtk_widget_set_margin_end (detector_np_visibility_toggle_btn, MEDIUM_SPACING);
	gtk_widget_set_margin_start (detector_np_visibility_toggle_btn, MEDIUM_SPACING);

	gtk_box_append (GTK_BOX (box_detector_prompts), detector_np_visibility_toggle_btn);
	gtk_box_append (GTK_BOX (box_detector_prompts), detector_neg_scr);

	// Detector Widgets
	box_detector_widgets = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_set_margin_end (box_detector_widgets, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_detector_widgets, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (box_detector_widgets, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_img2img_inner), box_detector_widgets);

	detector_dd = gen_models_dd(DETECTOR_PATH, app_data->detector_string);
	if (detector_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_hexpand (detector_dd, TRUE);
	gtk_box_append (GTK_BOX (box_detector_widgets), detector_dd);

	detector_check = gtk_check_button_new_with_label("Enable ADetailer");
	gtk_widget_add_css_class(detector_check, "custom_check");
	gtk_check_button_set_active(GTK_CHECK_BUTTON(detector_check), FALSE);
	gtk_box_append (GTK_BOX (box_detector_widgets), detector_check);

	box_detector_buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_detector_buttons), TRUE);
	gtk_widget_set_margin_end (box_detector_buttons, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_detector_buttons, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (box_detector_buttons, LARGE_SPACING);
	gtk_widget_set_hexpand (box_detector_buttons, TRUE);
	gtk_box_append (GTK_BOX (box_img2img_inner), box_detector_buttons);

	box_detector_buttons_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_detector_buttons), box_detector_buttons_col1);

	box_detector_buttons_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_detector_buttons), box_detector_buttons_col2);

	detector_confidence_lab = gtk_label_new ("Confidence");
	gtk_widget_add_css_class(detector_confidence_lab, "param_label");
	gtk_widget_set_halign(detector_confidence_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_buttons_col1), detector_confidence_lab);

	detector_confidence_spin = gtk_spin_button_new_with_range (0.05, 1.00, 0.05);
	gtk_widget_add_css_class(detector_confidence_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(detector_confidence_spin), TRUE);
	gtk_spin_button_set_snap_to_ticks (GTK_SPIN_BUTTON(detector_confidence_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(detector_confidence_spin), app_data->detector_confidence_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_confidence_spin), "Detection confidence threshold.");
	stop_spinbutton_scroll(detector_confidence_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_detector_buttons_col1), detector_confidence_spin);

	detector_mask_blur_lab = gtk_label_new ("Mask Blur");
	gtk_widget_add_css_class(detector_mask_blur_lab, "param_label");
	gtk_widget_set_halign(detector_mask_blur_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_buttons_col1), detector_mask_blur_lab);

	detector_mask_blur_spin = gtk_spin_button_new_with_range (1, 64, 1);
	gtk_widget_add_css_class(detector_mask_blur_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(detector_mask_blur_spin), TRUE);
	gtk_spin_button_set_snap_to_ticks (GTK_SPIN_BUTTON(detector_mask_blur_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(detector_mask_blur_spin), app_data->detector_mask_blur_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_mask_blur_spin), "Final composite feather radius.");
	stop_spinbutton_scroll(detector_mask_blur_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_detector_buttons_col1), detector_mask_blur_spin);

	detector_denoise_lab = gtk_label_new ("ADetailer Denoise Strength");
	gtk_widget_set_halign(detector_denoise_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(detector_denoise_lab, "param_label");
	gtk_box_append (GTK_BOX (box_detector_buttons_col1), detector_denoise_lab);
	
	detector_denoise_spin = gtk_spin_button_new_with_range (0.05, 1.0, 0.05);
	gtk_widget_add_css_class(detector_denoise_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(detector_denoise_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(detector_denoise_spin), app_data->detector_denoise_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_denoise_spin),
	"Controls how much the detected area is changed.\nThe higher the value, the stronger the changes.\nTakes precedence over 'Denoise Str'.");
	stop_spinbutton_scroll(detector_denoise_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_detector_buttons_col1), detector_denoise_spin);

	detector_inpaint_padding_lab = gtk_label_new ("Inpaint Padding");
	gtk_widget_add_css_class(detector_inpaint_padding_lab, "param_label");
	gtk_widget_set_halign(detector_inpaint_padding_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_buttons_col2), detector_inpaint_padding_lab);

	detector_inpaint_padding_spin = gtk_spin_button_new_with_range (16, 128, 16);
	gtk_widget_add_css_class(detector_inpaint_padding_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(detector_inpaint_padding_spin), TRUE);
	gtk_spin_button_set_snap_to_ticks (GTK_SPIN_BUTTON(detector_inpaint_padding_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(detector_inpaint_padding_spin), app_data->detector_inpaint_padding_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_inpaint_padding_spin), "Padding around the detected region.");
	stop_spinbutton_scroll(detector_inpaint_padding_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_detector_buttons_col2), detector_inpaint_padding_spin);

	detector_inpaint_size_lab = gtk_label_new ("Inpaint Resolution");
	gtk_widget_add_css_class(detector_inpaint_size_lab, "param_label");
	gtk_widget_set_halign(detector_inpaint_size_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_buttons_col2), detector_inpaint_size_lab);

	detector_inpaint_size_spin = gtk_spin_button_new_with_range (256, 1024, 64);
	gtk_widget_add_css_class(detector_inpaint_size_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(detector_inpaint_size_spin), TRUE);
	gtk_spin_button_set_snap_to_ticks (GTK_SPIN_BUTTON(detector_inpaint_size_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(detector_inpaint_size_spin), app_data->detector_inpaint_size_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_inpaint_size_spin), "Controls the resolution at which detected regions are refined.");
	stop_spinbutton_scroll(detector_inpaint_size_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_detector_buttons_col2), detector_inpaint_size_spin);

	detector_input_size_lab = gtk_label_new ("Input Size");
	gtk_widget_add_css_class(detector_input_size_lab, "param_label");
	gtk_widget_set_halign(detector_input_size_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_buttons_col2), detector_input_size_lab);

	detector_input_size_spin = gtk_spin_button_new_with_range (384, 1024, 32);
	gtk_widget_add_css_class(detector_input_size_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(detector_input_size_spin), TRUE);
	gtk_spin_button_set_snap_to_ticks (GTK_SPIN_BUTTON(detector_input_size_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(detector_input_size_spin), app_data->detector_input_size_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(detector_input_size_spin), "Square YOLO input size.");
	stop_spinbutton_scroll(detector_input_size_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_detector_buttons_col2), detector_input_size_spin);

	// Set Mask Inpaint Widgets

	mask_inpainting_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(mask_inpainting_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_img2img_inner), mask_inpainting_separator);

	mask_inpainting_lab = gtk_label_new ("Mask Inpainting ⓘ");
	gtk_widget_add_css_class(mask_inpainting_lab, "param_label");
	gtk_widget_set_margin_top (mask_inpainting_lab, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(mask_inpainting_lab, MEDIUM_SPACING);
	gtk_widget_set_tooltip_text(GTK_WIDGET(mask_inpainting_lab), "Regenerates selected areas of an image while preserving the rest.\nFor optimal results try using a inpainting-specific model.");
	gtk_widget_set_halign(mask_inpainting_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_img2img_inner), mask_inpainting_lab);

	box_img2img_bottom_buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_set_margin_end (box_img2img_bottom_buttons, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_img2img_bottom_buttons, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (box_img2img_bottom_buttons, LARGE_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_img2img_bottom_buttons), FALSE);
	gtk_box_append (GTK_BOX (box_img2img_inner), box_img2img_bottom_buttons);

	mask_img2img_btn = gtk_button_new_with_label ("Draw Mask");
	gtk_widget_set_hexpand (mask_img2img_btn, TRUE);
	gtk_widget_add_css_class(mask_img2img_btn, "custom_btn");
	gtk_widget_set_tooltip_text(GTK_WIDGET(mask_img2img_btn),
	"Create an inpaint mask to modify specific areas.");
	gtk_box_append (GTK_BOX (box_img2img_bottom_buttons), mask_img2img_btn);

	clear_mask_btn = gtk_button_new_from_icon_name ("edit-delete-symbolic");
	gtk_widget_add_css_class(clear_mask_btn, "custom_btn");
	gtk_widget_set_tooltip_text(GTK_WIDGET(clear_mask_btn),
	"Delete mask image.");
	gtk_box_append (GTK_BOX (box_img2img_bottom_buttons), clear_mask_btn);

	inpaint_check = gtk_check_button_new_with_label("Enable Inpaint");
	gtk_widget_add_css_class(inpaint_check, "custom_check");
	gtk_check_button_set_active(GTK_CHECK_BUTTON(inpaint_check), FALSE);
	gtk_box_append (GTK_BOX (box_img2img_bottom_buttons), inpaint_check);

	g_signal_connect(detector_check, "toggled", G_CALLBACK(toggle_img2img_mode), inpaint_check);
	g_signal_connect(inpaint_check, "toggled", G_CALLBACK(toggle_img2img_mode), detector_check);

	//Set Prompts Box
	box_prompts = gtk_box_new (GTK_ORIENTATION_VERTICAL, ZERO_SPACING);
	gtk_widget_set_size_request(box_prompts, 460, -1);
	gtk_widget_set_hexpand (box_prompts, TRUE);
	gtk_box_set_homogeneous (GTK_BOX (box_prompts), FALSE);
	gtk_widget_add_css_class(box_prompts, "inner_box");
	gtk_box_append (GTK_BOX (box_properties), box_prompts);
	
	box_pos_prompt = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_prompts), box_pos_prompt);
	
	box_neg_prompt = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_prompts), box_neg_prompt);	

	//Set Positive Prompt Widgets
	pos_scr = gtk_scrolled_window_new ();
	gtk_widget_set_size_request(pos_scr, -1, 250);
	
	pos_tv = gtk_text_view_new ();
	gtk_widget_add_css_class(pos_tv, "custom_entry");
	pos_tb = gtk_text_view_get_buffer (GTK_TEXT_VIEW (pos_tv));
	
	gtk_widget_set_hexpand (pos_tv, TRUE);
	gtk_widget_set_vexpand (pos_tv, TRUE);
	gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (pos_tv), GTK_WRAP_WORD_CHAR);

	if (spell_dict != NULL) {
		tv_enable_spell_check(GTK_TEXT_VIEW(pos_tv), spell_dict);
	}

	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (pos_scr), pos_tv);

	pp_visibility_toggle_btn = gen_visibility_toggle_button("Positive Prompt", "pos_prompt_label", pos_scr, "pos_expanded_bool", &app_data->pos_expanded_bool);

	gtk_box_append (GTK_BOX (box_pos_prompt), pp_visibility_toggle_btn);
	gtk_box_append (GTK_BOX (box_pos_prompt), pos_scr);

	//Set Negative Prompt Widgets
	neg_scr = gtk_scrolled_window_new ();
	gtk_widget_set_size_request(neg_scr, -1, 250);

	neg_tv = gtk_text_view_new ();
	gtk_widget_add_css_class(neg_tv, "custom_entry");
	neg_tb = gtk_text_view_get_buffer (GTK_TEXT_VIEW (neg_tv));
	
	gtk_widget_set_hexpand (neg_tv, TRUE);
	gtk_widget_set_vexpand (neg_tv, TRUE);
	gtk_text_view_set_wrap_mode (GTK_TEXT_VIEW (neg_tv), GTK_WRAP_WORD_CHAR);

	if (spell_dict != NULL) {
		tv_enable_spell_check(GTK_TEXT_VIEW(neg_tv), spell_dict);
		spell_dict_unref(spell_dict);
	}

	gtk_scrolled_window_set_child (GTK_SCROLLED_WINDOW (neg_scr), neg_tv);

	np_visibility_toggle_btn = gen_visibility_toggle_button("Negative Prompt", "neg_prompt_label", neg_scr, "neg_expanded_bool", &app_data->neg_expanded_bool);

	gtk_box_append (GTK_BOX (box_neg_prompt), np_visibility_toggle_btn);
	gtk_box_append (GTK_BOX (box_neg_prompt), neg_scr);

	//Set Checkpoint Widgets
	box_checkpoint = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_add_css_class(box_checkpoint, "inner_box");
	gtk_box_append (GTK_BOX (box_properties), box_checkpoint);
	
	checkpoint_lab = gtk_label_new ("Checkpoint (Required) ⓘ");
	gtk_widget_set_halign(checkpoint_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(checkpoint_lab, "param_label");
	gtk_widget_set_tooltip_text(checkpoint_lab, "Choose the base model file that drives image generation.");
	gtk_box_append (GTK_BOX (box_checkpoint), checkpoint_lab);

	generate_btn = gtk_button_new_with_label ("Add to Queue");
	gtk_widget_add_css_class(generate_btn, "gen_btn");
	gtk_widget_set_focusable(generate_btn, FALSE);
	
	checkpoint_dd = gen_checkpoint_dd(CHECKPOINTS_PATH, app_data->checkpoint_string, generate_btn);
	if (checkpoint_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_margin_end (checkpoint_dd, MEDIUM_SPACING);
	gtk_widget_set_margin_start (checkpoint_dd, MEDIUM_SPACING);
	gtk_widget_set_hexpand (checkpoint_dd, TRUE);
	gtk_box_append (GTK_BOX (box_checkpoint), checkpoint_dd);

	checkpoint_family_lab = gtk_label_new ("Model Family (Required) ⓘ");
	gtk_widget_set_halign(checkpoint_family_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(checkpoint_family_lab, "param_label");
	gtk_widget_set_tooltip_text(checkpoint_family_lab,
		"Sets the family of the chosen base model,\nselecting the wrong one will cause generation errors.");
	gtk_box_append (GTK_BOX (box_checkpoint), checkpoint_family_lab);
	
	checkpoint_family_dd = gen_const_dd(LIST_MODEL_FAMILIES, &app_data->checkpoint_family_index);
	if (checkpoint_family_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_margin_end (checkpoint_family_dd, MEDIUM_SPACING);
	gtk_widget_set_margin_start (checkpoint_family_dd, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (checkpoint_family_dd, LARGE_SPACING);
	gtk_widget_set_hexpand (checkpoint_family_dd, TRUE);
	gtk_box_append(GTK_BOX(box_checkpoint), checkpoint_family_dd);

	//Set Model Adapters Widgets
	box_model_adapters = gtk_box_new(GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_box_set_homogeneous (GTK_BOX(box_model_adapters), FALSE);
	gtk_widget_add_css_class(box_model_adapters, "inner_box");

	box_model_adapters_inner = gtk_box_new(GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_set_margin_end(box_model_adapters_inner, MEDIUM_SPACING);
	gtk_widget_set_margin_start(box_model_adapters_inner, MEDIUM_SPACING);

	box_model_adapters_cards = gtk_box_new(GTK_ORIENTATION_VERTICAL, SMALL_SPACING);

	model_adapters_visibility_toggle_btn = gen_visibility_toggle_button("Model Adapters", "param_label", box_model_adapters_inner, "model_adapters_expanded_bool", &app_data->model_adapters_expanded_bool);
	gtk_box_append(GTK_BOX(box_model_adapters), model_adapters_visibility_toggle_btn);

	gtk_box_append(GTK_BOX(box_model_adapters), box_model_adapters_inner);
	gtk_box_append(GTK_BOX(box_properties), box_model_adapters);

	//Set LoRA Widgets
	lora_lab = gtk_label_new("Add LoRA");
	gtk_widget_set_halign(lora_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(lora_lab, "param_label");
	gtk_box_append(GTK_BOX(box_model_adapters_inner), lora_lab);

	box_lora_widgets = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous(GTK_BOX(box_lora_widgets), FALSE);
	gtk_box_append(GTK_BOX(box_model_adapters_inner), box_lora_widgets);
	
	lora_dd = gen_adapter_dd(LORAS_PATH, box_model_adapters_cards, ADAPTER_LORA);
	if (lora_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_hexpand(lora_dd, TRUE);
	gtk_box_append(GTK_BOX(box_lora_widgets), lora_dd);

	lora_triggers_btn = gtk_button_new_from_icon_name("document-properties-symbolic");
	gtk_widget_add_css_class(lora_triggers_btn, "custom_btn");
	gtk_widget_set_tooltip_text(lora_triggers_btn, "Manage trigger words for the selected LoRA.");
	gtk_box_append(GTK_BOX(box_lora_widgets), lora_triggers_btn);

	//Set Embeddings Widgets
	embedding_lab = gtk_label_new("Add Embedding");
	gtk_widget_set_halign(embedding_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(embedding_lab, "param_label");
	gtk_box_append(GTK_BOX(box_model_adapters_inner), embedding_lab);

	embedding_dd = gen_adapter_dd(EMBEDDINGS_PATH, box_model_adapters_cards, ADAPTER_EMBEDDING);
	if (embedding_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_margin_bottom(embedding_dd, LARGE_SPACING);
	gtk_box_append(GTK_BOX(box_model_adapters_inner), embedding_dd);

	adapters_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(adapters_separator, "horiz_separator");
	gtk_box_append(GTK_BOX(box_model_adapters_inner), adapters_separator);
	gtk_box_append(GTK_BOX(box_model_adapters_inner), box_model_adapters_cards);

	//Set add-ons Widgets

	box_addons = gtk_box_new (GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_addons), FALSE);
	gtk_widget_add_css_class(box_addons, "inner_box");

	box_addons_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_set_margin_end (box_addons_inner, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_addons_inner, MEDIUM_SPACING);

	addons_visibility_toggle_btn = gen_visibility_toggle_button("Extra Addons", "param_label", box_addons_inner, "addons_expanded_bool", &app_data->addons_expanded_bool);
	gtk_box_append (GTK_BOX (box_addons), addons_visibility_toggle_btn);

	gtk_box_append (GTK_BOX (box_addons), box_addons_inner);
	gtk_box_append (GTK_BOX (box_properties), box_addons);
	
	//Set VAE Widgets

	vae_lab = gtk_label_new ("VAE");
	gtk_widget_set_halign(vae_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(vae_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), vae_lab);

	vae_dd = gen_models_dd(VAES_PATH, app_data->vae_string);
	if (vae_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_box_append (GTK_BOX (box_addons_inner), vae_dd);

	//Set CNet Widgets
	
	cnet_lab = gtk_label_new ("Control Net");
	gtk_widget_set_halign(cnet_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(cnet_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), cnet_lab);
	
	cnet_dd = gen_models_dd(CONTROLNET_PATH, app_data->cnet_string);
	if (cnet_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_box_append (GTK_BOX (box_addons_inner), cnet_dd);
	
	//Set Upscaler Widgets

	upscaler_lab = gtk_label_new ("Upscaler");
	gtk_widget_set_halign(upscaler_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(upscaler_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), upscaler_lab);

	upscaler_dd = gen_models_dd(UPSCALES_PATH, app_data->upscaler_string);
	if (upscaler_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_box_append (GTK_BOX (box_addons_inner), upscaler_dd);

	//Set Clip_l Widgets
	
	clip_l_lab = gtk_label_new ("Clip_l");
	gtk_widget_set_halign(clip_l_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(clip_l_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), clip_l_lab);
	
	clip_l_dd = gen_models_dd(CLIPS_PATH, app_data->clip_l_string);
	if (clip_l_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_box_append (GTK_BOX (box_addons_inner), clip_l_dd);
	
	//Set Clip_g Widgets
	
	clip_g_lab = gtk_label_new ("Clip_g");
	gtk_widget_set_halign(clip_g_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(clip_g_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), clip_g_lab);
	
	clip_g_dd = gen_models_dd(CLIPS_PATH, app_data->clip_g_string);
	if (clip_g_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_box_append (GTK_BOX (box_addons_inner), clip_g_dd);
	
	//Set Text Encoder Widgets
	
	box_text_encoder = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_addons_inner), box_text_encoder);
	
	text_enc_lab = gtk_label_new ("Text Encoder(T5xxl/LLM)");
	gtk_widget_set_halign(text_enc_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(text_enc_lab, "param_label");
	gtk_box_append (GTK_BOX (box_text_encoder), text_enc_lab);
	
	box_text_encoder_buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_text_encoder), box_text_encoder_buttons);
	
	text_enc_dd = gen_models_dd(TEXT_ENCODERS_PATH, app_data->text_enc_string);
	if (text_enc_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_margin_bottom (text_enc_dd, LARGE_SPACING);
	gtk_widget_set_hexpand (text_enc_dd, TRUE);
	gtk_box_append (GTK_BOX (box_text_encoder_buttons), text_enc_dd);
	
	llm_check = gtk_check_button_new_with_label("LLM");
	gtk_widget_add_css_class(llm_check, "custom_check");
	gtk_check_button_set_active(GTK_CHECK_BUTTON(llm_check), app_data->llm_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(llm_check), "Enables LLM-based text encoding instead of the default diffusion-model text encoder.");
	gtk_box_append (GTK_BOX (box_text_encoder_buttons), llm_check);
	
	//Set LLM Vision Model Widgets
	
	llm_vision_lab = gtk_label_new ("LLM Vision Model");
	gtk_widget_set_halign(llm_vision_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(llm_vision_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), llm_vision_lab);
	
	llm_vision_dd = gen_models_dd(LLM_VISION_PATH, app_data->llm_vision_string);
	if (llm_vision_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_box_append (GTK_BOX (box_addons_inner), llm_vision_dd);
	
	//Set Tokenizer Widgets
	
	tokenizer_lab = gtk_label_new ("Tokenizer");
	gtk_widget_set_halign(tokenizer_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(tokenizer_lab, "param_label");
	gtk_box_append (GTK_BOX (box_addons_inner), tokenizer_lab);
	
	tokenizer_dd = gen_models_dd(TOKENIZER_PATH, app_data->tokenizer_string);
	if (tokenizer_dd == NULL) g_application_quit(G_APPLICATION(app));
	gtk_widget_set_margin_bottom (tokenizer_dd, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_addons_inner), tokenizer_dd);

	//Set Parameters Widgets
	box_params = gtk_box_new (GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_widget_add_css_class(box_params, "inner_box");
	gtk_box_append (GTK_BOX (box_properties), box_params);
	
	//Set Parameters First Row Widgets
	
	box_params_row1 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_params_row1), TRUE);
	gtk_widget_set_margin_end (box_params_row1, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row1, MEDIUM_SPACING);
	gtk_widget_set_hexpand (box_params_row1, TRUE);
	gtk_box_append (GTK_BOX (box_params), box_params_row1);

	box_params_row1_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row1), box_params_row1_col1);

	box_params_row1_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row1), box_params_row1_col2);
	
	//Set Width Widgets

	width_lab = gtk_label_new ("Width");
	gtk_widget_add_css_class(width_lab, "param_label");
	gtk_widget_set_halign(width_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_params_row1_col1), width_lab);
	
	width_dd = gen_const_dd(LIST_RESOLUTIONS_STR, &app_data->w_index);
	gtk_widget_set_tooltip_text(width_dd, "Controls the width of the generated image.\nRight-click to swap width and height values.");
	gtk_box_append (GTK_BOX (box_params_row1_col1), width_dd);

	gesture_width_dd = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(gesture_width_dd), GDK_BUTTON_SECONDARY);
	gtk_widget_add_controller(width_dd, GTK_EVENT_CONTROLLER(gesture_width_dd));

	//Set Height Widgets
	
	height_lab = gtk_label_new ("Height");
	gtk_widget_add_css_class(height_lab, "param_label");
	gtk_widget_set_halign(height_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_params_row1_col2), height_lab);
	
	height_dd = gen_const_dd(LIST_RESOLUTIONS_STR, &app_data->h_index);
	gtk_widget_set_tooltip_text(height_dd, "Controls the height of the generated image.\nRight-click to swap width and height values.");
	gtk_box_append (GTK_BOX (box_params_row1_col2), height_dd);

	gesture_height_dd = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(gesture_height_dd), GDK_BUTTON_SECONDARY);
	gtk_widget_add_controller(height_dd, GTK_EVENT_CONTROLLER(gesture_height_dd));

	//Set Parameters Second Row Widgets
	
	box_params_row2 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_params_row2), TRUE);
	gtk_widget_set_margin_end (box_params_row2, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row2, MEDIUM_SPACING);
	gtk_widget_set_hexpand (box_params_row2, TRUE);
	gtk_box_append (GTK_BOX (box_params), box_params_row2);

	box_params_row2_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row2), box_params_row2_col1);

	box_params_row2_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row2), box_params_row2_col2);
	
	//Set Steps Widgets
	
	steps_lab = gtk_label_new ("Steps");
	gtk_widget_add_css_class(steps_lab, "param_label");
	gtk_widget_set_halign(steps_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_params_row2_col1), steps_lab);
	
	steps_spin = gtk_spin_button_new_with_range (1.0, 150.0, 1.0);
	gtk_widget_add_css_class(steps_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(steps_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(steps_spin), app_data->steps_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(steps_spin),
	"Number of refinement steps. More steps = higher detail but slower.\n20–40 is usually best.");
	stop_spinbutton_scroll(steps_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row2_col1), steps_spin);
	
	//Set Batch count Widgets
	
	batch_count_lab = gtk_label_new ("Batch count");
	gtk_widget_add_css_class(batch_count_lab, "param_label");
	gtk_widget_set_halign(batch_count_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_params_row2_col2), batch_count_lab);

	batch_count_spin = gtk_spin_button_new_with_range (1.0, 50.0, 1.0);
	gtk_widget_add_css_class(batch_count_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(batch_count_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(batch_count_spin), app_data->batch_count_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(batch_count_spin),
	"How many images to generate one after another.\nDoesn’t use extra VRAM.");
	stop_spinbutton_scroll(batch_count_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row2_col2), batch_count_spin);
	
	//Set Parameters Third Row Widgets
	
	box_params_row3 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_params_row3), TRUE);
	gtk_widget_set_margin_end (box_params_row3, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row3, MEDIUM_SPACING);
	gtk_widget_set_hexpand (box_params_row3, TRUE);
	gtk_box_append (GTK_BOX (box_params), box_params_row3);

	box_params_row3_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row3), box_params_row3_col1);

	box_params_row3_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row3), box_params_row3_col2);
	
	//Set Sampler Widgets
	
	sampler_lab = gtk_label_new ("Sampler");
	gtk_widget_add_css_class(sampler_lab, "param_label");
	gtk_widget_set_halign(sampler_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_params_row3_col1), sampler_lab);
	
	sampler_dd = gen_const_dd(LIST_SAMPLES, &app_data->sampler_index);
	gtk_box_append (GTK_BOX (box_params_row3_col1), sampler_dd);
	
	//Set Scheduler Widgets
	
	scheduler_lab = gtk_label_new ("Scheduler");
	gtk_widget_add_css_class(scheduler_lab, "param_label");
	gtk_widget_set_halign(scheduler_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_params_row3_col2), scheduler_lab);
	
	scheduler_dd = gen_const_dd(LIST_SCHEDULES, &app_data->scheduler_index);
	gtk_box_append (GTK_BOX (box_params_row3_col2), scheduler_dd);
	
	//Set Parameters Fourth Row Widgets
	
	box_params_row4 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_params_row4), TRUE);
	gtk_widget_set_margin_end (box_params_row4, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row4, MEDIUM_SPACING);
	gtk_widget_set_hexpand (box_params_row4, TRUE);
	gtk_box_append (GTK_BOX (box_params), box_params_row4);

	box_params_row4_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row4), box_params_row4_col1);

	box_params_row4_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row4), box_params_row4_col2);
	
	//Set CFG Widgets
	
	cfg_lab = gtk_label_new ("CFG Scale");
	gtk_widget_set_halign(cfg_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(cfg_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row4_col1), cfg_lab);
	
	cfg_spin = gtk_spin_button_new_with_range (1, 30.0, 0.5);
	gtk_widget_add_css_class(cfg_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(cfg_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(cfg_spin), app_data->cfg_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(cfg_spin),
	"Controls how strongly the prompt influences the generated image.\nHigher values make the output more closely follow the prompt.\nTypical range: 6-12.");
	stop_spinbutton_scroll(cfg_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row4_col1), cfg_spin);
	
	//Set Denoise Widgets
	
	denoise_lab = gtk_label_new ("Denoise Str");
	gtk_widget_set_halign(denoise_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(denoise_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row4_col2), denoise_lab);
	
	denoise_spin = gtk_spin_button_new_with_range (0, 1.0, 0.05);
	gtk_widget_add_css_class(denoise_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(denoise_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(denoise_spin), app_data->denoise_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(denoise_spin),
	"Controls how much the original image is changed.\nValues near 1.0 heavily modify or replace the image.\nValues near 0 preserve the original image with minimal changes.");
	stop_spinbutton_scroll(denoise_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row4_col2), denoise_spin);
	
	//Set Parameters Fifth Row Widgets
	
	box_params_row5 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_set_margin_end (box_params_row5, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row5, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_params), box_params_row5);
	
	//Set Seed Widgets
	
	seed_lab = gtk_label_new ("Seed");
	gtk_widget_set_halign(seed_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(seed_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row5), seed_lab);
	
	seed_entry = gtk_entry_new();
	gtk_widget_add_css_class(seed_entry, "custom_seed_entry");
	gtk_entry_set_icon_from_icon_name(GTK_ENTRY(seed_entry), GTK_ENTRY_ICON_SECONDARY, "media-playlist-shuffle-symbolic");
	gtk_entry_set_icon_activatable(GTK_ENTRY(seed_entry), GTK_ENTRY_ICON_SECONDARY, TRUE);
	gtk_entry_set_icon_tooltip_text(GTK_ENTRY(seed_entry), GTK_ENTRY_ICON_SECONDARY, "Sets to -1 = random seed");
	g_signal_connect(seed_entry, "icon-release", G_CALLBACK(random_seed_btn_toggle), NULL);
	char seed_str[LONGLONG_STR_SIZE];
	g_snprintf(seed_str, sizeof seed_str, "%" G_GINT64_FORMAT, app_data->seed_value);
	gtk_editable_set_text(GTK_EDITABLE(seed_entry), seed_str);
	g_signal_connect(gtk_editable_get_delegate(GTK_EDITABLE(seed_entry)), "insert-text", G_CALLBACK(seed_entry_int_filter), NULL);
	gtk_box_append (GTK_BOX (box_params_row5), seed_entry);
	
	//Set Parameters Sixth Row Widgets
	
	box_params_row6 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_params_row6), TRUE);
	gtk_widget_set_margin_end (box_params_row6, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row6, MEDIUM_SPACING);
	gtk_widget_set_hexpand (box_params_row6, TRUE);
	gtk_box_append (GTK_BOX (box_params), box_params_row6);

	box_params_row6_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row6), box_params_row6_col1);

	box_params_row6_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row6), box_params_row6_col2);
	
	//Set Clip Skip Widgets
	
	clip_skip_lab = gtk_label_new ("Clip Skip");
	gtk_widget_set_halign(clip_skip_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(clip_skip_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row6_col1), clip_skip_lab);
	
	clip_skip_spin = gtk_spin_button_new_with_range (0, 12.0, 1.0);
	gtk_widget_add_css_class(clip_skip_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(clip_skip_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(clip_skip_spin), app_data->clip_skip_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(clip_skip_spin),
	"Skips the last N layers of the text encoder output, reducing the influence of later CLIP layers.\nIf set to 0, the optimal value is automatically selected based on the checkpoint model.");
	stop_spinbutton_scroll(clip_skip_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row6_col1), clip_skip_spin);

	//Set Repeat Upscale Widgets

	upscale_passes_str_lab = gtk_label_new ("Upscale Runs");
	gtk_widget_set_halign(upscale_passes_str_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(upscale_passes_str_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row6_col2), upscale_passes_str_lab);
	
	upscale_passes_spin = gtk_spin_button_new_with_range (1.0, 8.0, 1.0);
	gtk_widget_add_css_class(upscale_passes_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(upscale_passes_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(upscale_passes_spin), app_data->up_repeat_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(upscale_passes_spin),
	"Number of times to run the upscaler sequentially.\nEach run applies the upscale process to the previous result,\nfurther increasing the image dimensions.");
	stop_spinbutton_scroll(upscale_passes_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row6_col2), upscale_passes_spin);
	
	//Set Parameters Seventh Row Widgets

	box_params_row7 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_params_row7), TRUE);
	gtk_widget_set_margin_end (box_params_row7, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_params_row7, MEDIUM_SPACING);
	gtk_widget_set_hexpand (box_params_row7, TRUE);
	gtk_box_append (GTK_BOX (box_params), box_params_row7);

	box_params_row7_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row7), box_params_row7_col1);

	box_params_row7_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_params_row7), box_params_row7_col2);
	
	//Set Control Net Strength Widgets

	cnet_strength_lab = gtk_label_new ("ControlNet Str");
	gtk_widget_set_halign(cnet_strength_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(cnet_strength_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row7_col1), cnet_strength_lab);
	
	cnet_strength_spin = gtk_spin_button_new_with_range (0, 1.0, 0.05);
	gtk_widget_add_css_class(cnet_strength_spin, "custom_spin");
	gtk_widget_set_margin_end (cnet_strength_spin, MEDIUM_SPACING);
	gtk_widget_set_margin_start (cnet_strength_spin, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (cnet_strength_spin, LARGE_SPACING);
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(cnet_strength_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(cnet_strength_spin), app_data->cnet_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(cnet_strength_spin),
	"Adjusts how strongly the ControlNet influences the image.\nValues near '1' force the output to match the control map strictly.\nValues near '0' allow the prompt more creative freedom.");
	stop_spinbutton_scroll(cnet_strength_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row7_col1), cnet_strength_spin);

	//Set Flow Shift Widgets

	flow_shift_lab = gtk_label_new ("Flow Shift");
	gtk_widget_set_halign(flow_shift_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(flow_shift_lab, "param_label");
	gtk_box_append (GTK_BOX (box_params_row7_col2), flow_shift_lab);
	
	flow_shift_spin = gtk_spin_button_new_with_range (0, 15.0, 0.1);
	gtk_widget_add_css_class(flow_shift_spin, "custom_spin");
	gtk_widget_set_margin_end (flow_shift_spin, MEDIUM_SPACING);
	gtk_widget_set_margin_start (flow_shift_spin, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (flow_shift_spin, LARGE_SPACING);
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(flow_shift_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(flow_shift_spin), app_data->flow_shift_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(flow_shift_spin),
	"Adjusts the timestep schedule for Flow models (SD 3.x, WAN, etc.).\nHigher values favor composition; lower values favor fine detail.\nSet to 0 (Auto) to use the model's default.");
	stop_spinbutton_scroll(flow_shift_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_params_row7_col2), flow_shift_spin);
	
	//Set Hires Widgets
	
	box_hires = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_hires), TRUE);
	gtk_widget_add_css_class(box_hires, "inner_box");
	gtk_box_append (GTK_BOX (box_properties), box_hires);
	
	box_hires_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_hires_col1), TRUE);
	gtk_widget_set_margin_start (box_hires_col1, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (box_hires_col1, LARGE_SPACING);
	gtk_box_append (GTK_BOX (box_hires), box_hires_col1);
	
	box_hires_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_hires_col2), TRUE);
	gtk_widget_set_margin_end (box_hires_col2, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (box_hires_col2, LARGE_SPACING);
	gtk_box_append (GTK_BOX (box_hires), box_hires_col2);

	//Set Hires DD Widgets

	hires_upscaler_lab = gtk_label_new ("Hires Upscaler");
	gtk_widget_add_css_class(hires_upscaler_lab, "param_label");
	gtk_widget_set_halign(hires_upscaler_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_hires_col1), hires_upscaler_lab);
	
	hires_upscaler_dd = gen_const_dd(LIST_HIRES_UPSCALERS, &app_data->hires_upscaler_index);
	gtk_box_append (GTK_BOX (box_hires_col1), hires_upscaler_dd);
	
	//Set Hires Scale Widgets

	hires_scale_lab = gtk_label_new ("Hires Scale");
	gtk_widget_set_halign(hires_scale_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(hires_scale_lab, "param_label");
	gtk_box_append (GTK_BOX (box_hires_col1), hires_scale_lab);
	
	hires_scale_spin = gtk_spin_button_new_with_range (1.0, 4.0, 0.05);
	gtk_widget_add_css_class(hires_scale_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(hires_scale_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(hires_scale_spin), app_data->hires_scale_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(hires_scale_spin),
	"Controls how much the image is enlarged during the Hires fix step.\nA value of 1.2 increases the image size by 20%, 2.0 doubles it,\nand 1.0 keeps the original size.");
	stop_spinbutton_scroll(hires_scale_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_hires_col1), hires_scale_spin);
	
	//Set Hires Steps Widgets

	hires_steps_lab = gtk_label_new ("Hires Steps");
	gtk_widget_set_halign(hires_steps_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(hires_steps_lab, "param_label");
	gtk_box_append (GTK_BOX (box_hires_col2), hires_steps_lab);
	
	hires_steps_spin = gtk_spin_button_new_with_range (1.0, 50.0, 1.0);
	gtk_widget_add_css_class(hires_steps_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(hires_steps_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(hires_steps_spin), app_data->hires_steps_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(hires_steps_spin),
	"Number of refinement steps used during Hires processing.\nMore steps = better detail, longer generation time.");
	stop_spinbutton_scroll(hires_steps_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_hires_col2), hires_steps_spin);
	
	//Set Hires Denoise Str Widgets

	hires_denoise_lab = gtk_label_new ("Hires Denoise Str");
	gtk_widget_set_halign(hires_denoise_lab, LABEL_ALIGNMENT);
	gtk_widget_add_css_class(hires_denoise_lab, "param_label");
	gtk_box_append (GTK_BOX (box_hires_col2), hires_denoise_lab);
	
	hires_denoise_spin = gtk_spin_button_new_with_range (0, 1.0, 0.05);
	gtk_widget_add_css_class(hires_denoise_spin, "custom_spin");
	gtk_spin_button_set_numeric (GTK_SPIN_BUTTON(hires_denoise_spin), TRUE);
	gtk_spin_button_set_value (GTK_SPIN_BUTTON(hires_denoise_spin), app_data->hires_denoise_value);
	gtk_widget_set_tooltip_text(GTK_WIDGET(hires_denoise_spin),
	"Controls how much the image is altered during Hires processing.\nHigher values allow greater changes and new details.");
	stop_spinbutton_scroll(hires_denoise_spin, properties_scrollable);
	gtk_box_append (GTK_BOX (box_hires_col2), hires_denoise_spin);
	
	
	//Set Extra Options Widgets

	box_extra_opts = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_add_css_class(box_extra_opts, "inner_box");

	box_extra_opts_inner = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);

	extra_opts_visibility_toggle_btn = gen_visibility_toggle_button("Extra Options", "param_label", box_extra_opts_inner, "extra_opts_expanded_bool", &app_data->extra_opts_expanded_bool);
	gtk_box_append (GTK_BOX (box_extra_opts), extra_opts_visibility_toggle_btn);

	gtk_box_append (GTK_BOX (box_extra_opts), box_extra_opts_inner);
	gtk_box_append (GTK_BOX (box_properties), box_extra_opts);
	
	// Miscellaneous Widgets
	
	miscellaneous_lab = gtk_label_new ("Miscellaneous");
	gtk_widget_add_css_class(miscellaneous_lab, "param_label");
	gtk_widget_set_halign(miscellaneous_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), miscellaneous_lab);
	
	box_extra_opts_row1 = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_set_margin_bottom(box_extra_opts_row1, MEDIUM_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_extra_opts_row1), TRUE);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), box_extra_opts_row1);
	
	box_extra_opts_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_extra_opts_col1), TRUE);
	gtk_box_append (GTK_BOX (box_extra_opts_row1), box_extra_opts_col1);
	
	box_extra_opts_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_extra_opts_col2), TRUE);
	gtk_box_append (GTK_BOX (box_extra_opts_row1), box_extra_opts_col2);
	
	mmap_check = gtk_check_button_new_with_label("Enable MMap");
	gtk_widget_add_css_class(mmap_check, "custom_check");
	gtk_widget_set_halign(mmap_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(mmap_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(mmap_check), app_data->mmap_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(mmap_check), "Speeds up model loading and reduces system RAM usage by\nreading files directly from your disk");
	gtk_box_append (GTK_BOX (box_extra_opts_col1), mmap_check);
	
	taesd_check = gtk_check_button_new_with_label("Enable TAESD");
	gtk_widget_add_css_class(taesd_check, "custom_check");
	gtk_widget_set_halign(taesd_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(taesd_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(taesd_check), app_data->taesd_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(taesd_check), "Use Tiny AutoEncoder for fast decoding\n(low quality).");
	gtk_box_append (GTK_BOX (box_extra_opts_col1), taesd_check);
	
	update_cache_check = gtk_check_button_new_with_label("Update Cache");
	gtk_widget_add_css_class(update_cache_check, "custom_check");
	gtk_widget_set_halign(update_cache_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(update_cache_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(update_cache_check), app_data->update_cache_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(update_cache_check), "Uncheck to prevent settings from saving in cache; resets on restart.");
	gtk_box_append (GTK_BOX (box_extra_opts_col2), update_cache_check);
	
	verbose_check = gtk_check_button_new_with_label("Terminal Verbose");
	gtk_widget_add_css_class(verbose_check, "custom_check");
	gtk_widget_set_halign(verbose_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(verbose_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(verbose_check), app_data->verbose_bool == ENABLED_OPT ? TRUE : FALSE);
	g_signal_connect(verbose_check, "toggled", G_CALLBACK(toggle_verbose_check_cb), app_data);
	gtk_widget_set_tooltip_text(GTK_WIDGET(verbose_check), "Print verbose on terminal.");
	gtk_box_append (GTK_BOX (box_extra_opts_col2), verbose_check);

	apply_lora_to_te_check = gtk_check_button_new_with_label("Apply Lora to Text Enconder");
	gtk_widget_add_css_class(apply_lora_to_te_check, "custom_check");
	gtk_widget_set_margin_bottom (apply_lora_to_te_check, MEDIUM_SPACING);
	gtk_widget_set_halign(apply_lora_to_te_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(apply_lora_to_te_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(apply_lora_to_te_check), app_data->apply_lora_to_te_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(
		GTK_WIDGET(apply_lora_to_te_check),
		"Disabling this may fix the issue\n"
		"'LoRA ... has no matching model weights'.\n"
		"It is recommended to keep it enabled for SD 1.5, for\n"
		"other models, disable it if you get the error above."
	);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), apply_lora_to_te_check);

	// Set Model-specific Args Widgets
	
	model_args_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(model_args_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), model_args_separator);

	model_args_lab = gtk_label_new ("Model-specific Args");
	gtk_widget_add_css_class(model_args_lab, "param_label");
	gtk_widget_set_margin_bottom(model_args_lab, MEDIUM_SPACING);
	gtk_widget_set_halign(model_args_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), model_args_lab);

	chroma_dit_mask_check = gtk_check_button_new_with_label("Enable Chroma DiT Masking");
	gtk_widget_add_css_class(chroma_dit_mask_check, "custom_check");
	gtk_widget_set_halign(chroma_dit_mask_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(chroma_dit_mask_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(chroma_dit_mask_check), app_data->chroma_dit_mask_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(chroma_dit_mask_check), "Uses a DiT mask to isolate and protect color channels.\nOn by default. Won't affect other checkpoint types.");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), chroma_dit_mask_check);

	qwen_zero_cond_t_check = gtk_check_button_new_with_label("Enable Qwen Image Zero Cond T");
	gtk_widget_add_css_class(qwen_zero_cond_t_check, "custom_check");
	gtk_widget_set_margin_bottom (qwen_zero_cond_t_check, MEDIUM_SPACING);
	gtk_widget_set_halign(qwen_zero_cond_t_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(qwen_zero_cond_t_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(qwen_zero_cond_t_check), app_data->qwen_zero_cond_t_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(qwen_zero_cond_t_check), "Enhances image edit fidelity and detail resolution.");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), qwen_zero_cond_t_check);

	qwen_2_turbo_sigma_preset_check = gtk_check_button_new_with_label("Enable Qwen 2.1 Turbo Sigma Preset");
	gtk_widget_add_css_class(qwen_2_turbo_sigma_preset_check, "custom_check");
	gtk_widget_set_margin_bottom (qwen_2_turbo_sigma_preset_check, MEDIUM_SPACING);
	gtk_widget_set_halign(qwen_2_turbo_sigma_preset_check, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(qwen_2_turbo_sigma_preset_check, GTK_ALIGN_CENTER);
	gtk_check_button_set_active(GTK_CHECK_BUTTON(qwen_2_turbo_sigma_preset_check), app_data->qwen_2_turbo_sigma_preset_bool == 1 ? TRUE : FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(qwen_2_turbo_sigma_preset_check), "Enable Qwen 2.1 Turbo fixed 8-step sigma schedule.");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), qwen_2_turbo_sigma_preset_check);
	
	//Set Extra Options Widgets
	
	fa_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(fa_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), fa_separator);
	
	fa_toggle_lab = gtk_label_new ("Flash Attention ⓘ");
	gtk_widget_add_css_class(fa_toggle_lab, "param_label");
	gtk_widget_set_margin_bottom(fa_toggle_lab, MEDIUM_SPACING);
	gtk_widget_set_tooltip_text(GTK_WIDGET(fa_toggle_lab), "Enables a faster, more memory-efficient attention method that\nreduces VRAM usage and can speed up image generation.");
	gtk_widget_set_halign(fa_toggle_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), fa_toggle_lab);
	
	box_fa_toggle = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_set_margin_end (box_fa_toggle, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_fa_toggle, MEDIUM_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_fa_toggle), TRUE);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), box_fa_toggle);
	
	fa_auto_btn = gtk_toggle_button_new_with_label("Auto");
	gtk_widget_add_css_class(fa_auto_btn, "toggle_btn");
	gtk_widget_set_hexpand(fa_auto_btn, TRUE);
	gtk_widget_set_vexpand(fa_auto_btn, FALSE);
	
	fa_diffusion_btn = gtk_toggle_button_new_with_label("Diffusion");
	gtk_widget_add_css_class(fa_diffusion_btn, "toggle_btn");
	gtk_widget_set_hexpand(fa_diffusion_btn, TRUE);
	gtk_widget_set_vexpand(fa_diffusion_btn, FALSE);
	
	fa_full_btn = gtk_toggle_button_new_with_label("Full");
	gtk_widget_add_css_class(fa_full_btn, "toggle_btn");
	gtk_widget_set_hexpand(fa_full_btn, TRUE);
	gtk_widget_set_vexpand(fa_full_btn, FALSE);
	
	gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(fa_diffusion_btn), GTK_TOGGLE_BUTTON(fa_auto_btn));
	gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(fa_full_btn), GTK_TOGGLE_BUTTON(fa_auto_btn));
	
	if (app_data->flash_attn_value == 2) {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fa_full_btn), TRUE);
	} else if (app_data->flash_attn_value == 1) {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fa_diffusion_btn), TRUE);
	} else {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(fa_auto_btn), TRUE);
	}
	
	g_signal_connect(fa_auto_btn, "toggled", G_CALLBACK(toggle_fa_options), &app_data->flash_attn_value);
	g_signal_connect(fa_diffusion_btn, "toggled", G_CALLBACK(toggle_fa_options), &app_data->flash_attn_value);
	g_signal_connect(fa_full_btn, "toggled", G_CALLBACK(toggle_fa_options), &app_data->flash_attn_value);
	
	gtk_box_append(GTK_BOX(box_fa_toggle), fa_auto_btn);
	gtk_box_append(GTK_BOX(box_fa_toggle), fa_diffusion_btn);
	gtk_box_append(GTK_BOX(box_fa_toggle), fa_full_btn);

	lora_mode_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(lora_mode_separator, "horiz_separator");
	gtk_widget_set_margin_top(lora_mode_separator, LARGE_SPACING);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), lora_mode_separator);

	lora_mode_toggle_lab = gtk_label_new ("LoRA Apply Mode ⓘ");
	gtk_widget_add_css_class(lora_mode_toggle_lab, "param_label");
	gtk_widget_set_margin_bottom(lora_mode_toggle_lab, MEDIUM_SPACING);
	gtk_widget_set_tooltip_text(GTK_WIDGET(lora_mode_toggle_lab), "Controls how LoRA weights are applied during generation.\nAuto: sd.cpp default.\nMerge: merges into model weights for faster inference.\nForward: applies at runtime.");
	gtk_widget_set_halign(lora_mode_toggle_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), lora_mode_toggle_lab);

	box_lora_mode_toggle = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_set_margin_end (box_lora_mode_toggle, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_lora_mode_toggle, MEDIUM_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_lora_mode_toggle), TRUE);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), box_lora_mode_toggle);

	lora_mode_auto_btn = gtk_toggle_button_new_with_label("Auto");
	gtk_widget_add_css_class(lora_mode_auto_btn, "toggle_btn");
	gtk_widget_set_hexpand(lora_mode_auto_btn, TRUE);
	gtk_widget_set_vexpand(lora_mode_auto_btn, FALSE);

	lora_mode_merge_btn = gtk_toggle_button_new_with_label("Merge");
	gtk_widget_add_css_class(lora_mode_merge_btn, "toggle_btn");
	gtk_widget_set_hexpand(lora_mode_merge_btn, TRUE);
	gtk_widget_set_vexpand(lora_mode_merge_btn, FALSE);

	lora_mode_forward_btn = gtk_toggle_button_new_with_label("Forward");
	gtk_widget_add_css_class(lora_mode_forward_btn, "toggle_btn");
	gtk_widget_set_hexpand(lora_mode_forward_btn, TRUE);
	gtk_widget_set_vexpand(lora_mode_forward_btn, FALSE);

	gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(lora_mode_merge_btn), GTK_TOGGLE_BUTTON(lora_mode_auto_btn));
	gtk_toggle_button_set_group(GTK_TOGGLE_BUTTON(lora_mode_forward_btn), GTK_TOGGLE_BUTTON(lora_mode_auto_btn));

	if (app_data->lora_apply_mode_value == 2) {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(lora_mode_forward_btn), TRUE);
	} else if (app_data->lora_apply_mode_value == 1) {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(lora_mode_merge_btn), TRUE);
	} else {
		gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(lora_mode_auto_btn), TRUE);
	}

	g_signal_connect(lora_mode_auto_btn, "toggled", G_CALLBACK(toggle_lora_apply_mode), &app_data->lora_apply_mode_value);
	g_signal_connect(lora_mode_merge_btn, "toggled", G_CALLBACK(toggle_lora_apply_mode), &app_data->lora_apply_mode_value);
	g_signal_connect(lora_mode_forward_btn, "toggled", G_CALLBACK(toggle_lora_apply_mode), &app_data->lora_apply_mode_value);

	gtk_box_append(GTK_BOX(box_lora_mode_toggle), lora_mode_auto_btn);
	gtk_box_append(GTK_BOX(box_lora_mode_toggle), lora_mode_merge_btn);
	gtk_box_append(GTK_BOX(box_lora_mode_toggle), lora_mode_forward_btn);
	
	// VAE Tiling Widgets
	
	vae_tiling_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(vae_tiling_separator, "horiz_separator");
	gtk_widget_set_margin_top(vae_tiling_separator, LARGE_SPACING);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), vae_tiling_separator);
	
	vae_tiling_lab = gtk_label_new ("VAE Tiling ⓘ");
	gtk_widget_add_css_class(vae_tiling_lab, "param_label");
	gtk_widget_set_margin_bottom(vae_tiling_lab, MEDIUM_SPACING);
	gtk_widget_set_halign(vae_tiling_lab, LABEL_ALIGNMENT);
	gtk_widget_set_tooltip_text(GTK_WIDGET(vae_tiling_lab), "Process VAE in tiles to reduce memory usage.");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), vae_tiling_lab);
	
	vae_tiling_dd = gen_const_dd(LIST_VAE_TILE_SIZES, &app_data->vae_tiling_index);
	gtk_widget_set_margin_end (vae_tiling_dd, MEDIUM_SPACING);
	gtk_widget_set_margin_start (vae_tiling_dd, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom (vae_tiling_dd, LARGE_SPACING);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), vae_tiling_dd);
	
	// Backend Manager Widgets
	backends_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(backends_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_extra_opts_inner), backends_separator);

	backend_info_btn = gtk_button_new_with_label ("Backends ⓘ");
	gtk_widget_add_css_class(backend_info_btn, "label_btn");
	gtk_widget_set_tooltip_text(GTK_WIDGET(backend_info_btn), "Click to check available backends.");
	gtk_widget_set_hexpand (backend_info_btn, FALSE);
	gtk_widget_set_halign(backend_info_btn, GTK_ALIGN_CENTER);
	g_signal_connect (backend_info_btn, "clicked", G_CALLBACK (get_backend_info), win);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), backend_info_btn);
	
	box_backends = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_widget_add_css_class(box_backends, "inner_box");
	gtk_widget_set_margin_bottom (box_backends, LARGE_SPACING);
	gtk_widget_set_margin_end (box_backends, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_backends, MEDIUM_SPACING);
	gtk_widget_set_margin_top (box_backends, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_backends), FALSE);
	gtk_box_append (GTK_BOX (box_extra_opts_inner), box_backends);
	
	// Diffusion Backend Widgets
	model_backend_lab = gtk_label_new ("Model Backend");
	gtk_widget_add_css_class(model_backend_lab, "param_label");
	gtk_widget_set_halign(model_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_backends), model_backend_lab);
	
	box_model_backend = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_model_backend), TRUE);
	gtk_widget_set_hexpand (box_model_backend, TRUE);
	gtk_widget_set_margin_end (box_model_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_model_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(box_model_backend, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_backends), box_model_backend);
	
	box_model_backend_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_model_backend), box_model_backend_col1);
	
	box_model_backend_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_model_backend), box_model_backend_col2);
	
	model_runtime_backend_lab = gtk_label_new ("Execution Device");
	gtk_widget_add_css_class(model_runtime_backend_lab, "param_label");
	gtk_widget_set_halign(model_runtime_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_model_backend_col1), model_runtime_backend_lab);
	
	model_runtime_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->model_runtime_backend_index);
	gtk_box_append (GTK_BOX (box_model_backend_col1), model_runtime_backend_dd);

	model_parameter_backend_lab = gtk_label_new ("Offload Device");
	gtk_widget_add_css_class(model_parameter_backend_lab, "param_label");
	gtk_widget_set_halign(model_parameter_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_model_backend_col2), model_parameter_backend_lab);
	
	model_parameter_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->model_param_backend_index);
	gtk_box_append (GTK_BOX (box_model_backend_col2), model_parameter_backend_dd);
	
	// Text-Encoder Backend Widgets
	
	te_backend_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(te_backend_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_backends), te_backend_separator);
	
	te_backend_lab = gtk_label_new ("Text Encoder Backend");
	gtk_widget_add_css_class(te_backend_lab, "param_label");
	gtk_widget_set_halign(te_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_backends), te_backend_lab);
	
	box_te_backend = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_te_backend), TRUE);
	gtk_widget_set_hexpand (box_te_backend, TRUE);
	gtk_widget_set_margin_end (box_te_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_te_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(box_te_backend, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_backends), box_te_backend);
	
	box_te_backend_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_te_backend), box_te_backend_col1);
	
	box_te_backend_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_te_backend), box_te_backend_col2);
	
	te_runtime_backend_lab = gtk_label_new ("Execution Device");
	gtk_widget_add_css_class(te_runtime_backend_lab, "param_label");
	gtk_widget_set_halign(te_runtime_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_te_backend_col1), te_runtime_backend_lab);
	
	te_runtime_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->te_runtime_backend_index);
	gtk_box_append (GTK_BOX (box_te_backend_col1), te_runtime_backend_dd);

	te_parameter_backend_lab = gtk_label_new ("Offload Device");
	gtk_widget_add_css_class(te_parameter_backend_lab, "param_label");
	gtk_widget_set_halign(te_parameter_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_te_backend_col2), te_parameter_backend_lab);
	
	te_parameter_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->te_param_backend_index);
	gtk_box_append (GTK_BOX (box_te_backend_col2), te_parameter_backend_dd);
	
	// VAE Backend Widgets
	
	vae_backend_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(vae_backend_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_backends), vae_backend_separator);
	
	vae_backend_lab = gtk_label_new ("VAE Backend");
	gtk_widget_add_css_class(vae_backend_lab, "param_label");
	gtk_widget_set_halign(vae_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_backends), vae_backend_lab);
	
	box_vae_backend = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_vae_backend), TRUE);
	gtk_widget_set_hexpand (box_vae_backend, TRUE);
	gtk_widget_set_margin_end (box_vae_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_vae_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(box_vae_backend, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_backends), box_vae_backend);
	
	box_vae_backend_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_vae_backend), box_vae_backend_col1);
	
	box_vae_backend_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_vae_backend), box_vae_backend_col2);
	
	vae_runtime_backend_lab = gtk_label_new ("Execution Device");
	gtk_widget_add_css_class(vae_runtime_backend_lab, "param_label");
	gtk_widget_set_halign(vae_runtime_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_vae_backend_col1), vae_runtime_backend_lab);
	
	vae_runtime_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->vae_runtime_backend_index);
	gtk_box_append (GTK_BOX (box_vae_backend_col1), vae_runtime_backend_dd);

	vae_parameter_backend_lab = gtk_label_new ("Offload Device");
	gtk_widget_add_css_class(vae_parameter_backend_lab, "param_label");
	gtk_widget_set_halign(vae_parameter_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_vae_backend_col2), vae_parameter_backend_lab);
	
	vae_parameter_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->vae_param_backend_index);
	gtk_box_append (GTK_BOX (box_vae_backend_col2), vae_parameter_backend_dd);
	
	// CNet Backend Widgets
	
	cnet_backend_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(cnet_backend_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_backends), cnet_backend_separator);
	
	cnet_backend_lab = gtk_label_new ("CNet Backend");
	gtk_widget_add_css_class(cnet_backend_lab, "param_label");
	gtk_widget_set_halign(cnet_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_backends), cnet_backend_lab);
	
	box_cnet_backend = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_cnet_backend), TRUE);
	gtk_widget_set_hexpand (box_cnet_backend, TRUE);
	gtk_widget_set_margin_end (box_cnet_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_cnet_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(box_cnet_backend, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_backends), box_cnet_backend);
	
	box_cnet_backend_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_cnet_backend), box_cnet_backend_col1);
	
	box_cnet_backend_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_cnet_backend), box_cnet_backend_col2);
	
	cnet_runtime_backend_lab = gtk_label_new ("Execution Device");
	gtk_widget_add_css_class(cnet_runtime_backend_lab, "param_label");
	gtk_widget_set_halign(cnet_runtime_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_cnet_backend_col1), cnet_runtime_backend_lab);
	
	cnet_runtime_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->cnet_runtime_backend_index);
	gtk_box_append (GTK_BOX (box_cnet_backend_col1), cnet_runtime_backend_dd);

	cnet_parameter_backend_lab = gtk_label_new ("Offload Device");
	gtk_widget_add_css_class(cnet_parameter_backend_lab, "param_label");
	gtk_widget_set_halign(cnet_parameter_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_cnet_backend_col2), cnet_parameter_backend_lab);
	
	cnet_parameter_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->cnet_param_backend_index);
	gtk_box_append (GTK_BOX (box_cnet_backend_col2), cnet_parameter_backend_dd);
	
	// Upscaler Backend Widgets
	
	upscaler_backend_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(upscaler_backend_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_backends), upscaler_backend_separator);
	
	upscaler_backend_lab = gtk_label_new ("Upscaler Backend");
	gtk_widget_add_css_class(upscaler_backend_lab, "param_label");
	gtk_widget_set_halign(upscaler_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_backends), upscaler_backend_lab);
	
	box_upscaler_backend = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_upscaler_backend), TRUE);
	gtk_widget_set_hexpand (box_upscaler_backend, TRUE);
	gtk_widget_set_margin_end (box_upscaler_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_upscaler_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(box_upscaler_backend, MEDIUM_SPACING);
	gtk_box_append (GTK_BOX (box_backends), box_upscaler_backend);
	
	box_upscaler_backend_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_upscaler_backend), box_upscaler_backend_col1);
	
	box_upscaler_backend_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_upscaler_backend), box_upscaler_backend_col2);
	
	upscaler_runtime_backend_lab = gtk_label_new ("Execution Device");
	gtk_widget_add_css_class(upscaler_runtime_backend_lab, "param_label");
	gtk_widget_set_halign(upscaler_runtime_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_upscaler_backend_col1), upscaler_runtime_backend_lab);
	
	upscaler_runtime_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->upscaler_runtime_backend_index);
	gtk_box_append (GTK_BOX (box_upscaler_backend_col1), upscaler_runtime_backend_dd);

	upscaler_parameter_backend_lab = gtk_label_new ("Offload Device");
	gtk_widget_add_css_class(upscaler_parameter_backend_lab, "param_label");
	gtk_widget_set_halign(upscaler_parameter_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_upscaler_backend_col2), upscaler_parameter_backend_lab);
	
	upscaler_parameter_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->upscaler_param_backend_index);
	gtk_box_append (GTK_BOX (box_upscaler_backend_col2), upscaler_parameter_backend_dd);
	
	// Detector Backend Widgets
	
	detector_backend_separator = gtk_separator_new(GTK_ORIENTATION_HORIZONTAL);
	gtk_widget_add_css_class(detector_backend_separator, "horiz_separator");
	gtk_box_append (GTK_BOX (box_backends), detector_backend_separator);
	
	detector_backend_lab = gtk_label_new ("Detector Backend");
	gtk_widget_add_css_class(detector_backend_lab, "param_label");
	gtk_widget_set_halign(detector_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_backends), detector_backend_lab);
	
	box_detector_backend = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_detector_backend), TRUE);
	gtk_widget_set_hexpand (box_detector_backend, TRUE);
	gtk_widget_set_margin_end (box_detector_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_start (box_detector_backend, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(box_detector_backend, LARGE_SPACING);
	gtk_box_append (GTK_BOX (box_backends), box_detector_backend);
	
	box_detector_backend_col1 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_detector_backend), box_detector_backend_col1);
	
	box_detector_backend_col2 = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_append (GTK_BOX (box_detector_backend), box_detector_backend_col2);
	
	detector_runtime_backend_lab = gtk_label_new ("Execution Device");
	gtk_widget_add_css_class(detector_runtime_backend_lab, "param_label");
	gtk_widget_set_halign(detector_runtime_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_backend_col1), detector_runtime_backend_lab);
	
	detector_runtime_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->detector_runtime_backend_index);
	gtk_box_append (GTK_BOX (box_detector_backend_col1), detector_runtime_backend_dd);

	detector_parameter_backend_lab = gtk_label_new ("Offload Device");
	gtk_widget_add_css_class(detector_parameter_backend_lab, "param_label");
	gtk_widget_set_halign(detector_parameter_backend_lab, LABEL_ALIGNMENT);
	gtk_box_append (GTK_BOX (box_detector_backend_col2), detector_parameter_backend_lab);
	
	detector_parameter_backend_dd = gen_const_dd(LIST_BACKENDS, &app_data->detector_param_backend_index);
	gtk_box_append (GTK_BOX (box_detector_backend_col2), detector_parameter_backend_dd);

	//Set Generation Box
	box_generation = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_generation), FALSE);
	gtk_box_append (GTK_BOX (box_left), box_generation);

	box_status = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_add_css_class(box_status, "status_box");
	gtk_widget_set_size_request(GTK_WIDGET(box_status), -1, 36);
	gtk_widget_set_margin_end (box_status, SMALL_SPACING);
	gtk_widget_set_margin_start (box_status, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_status), FALSE);
	gtk_box_append (GTK_BOX (box_generation), box_status);
	
	generation_label = gtk_label_new ("Ready");
	gtk_widget_add_css_class(generation_label, "generation_label");
	gtk_widget_set_hexpand (generation_label, TRUE);
	gtk_box_append (GTK_BOX (box_status), generation_label);
	app_data->generation_label = generation_label;

	queue_size_label = gtk_label_new ("Queue: 0");
	gtk_widget_add_css_class(queue_size_label, "queue_size_label");
	gtk_widget_set_margin_end (queue_size_label, LARGE_SPACING);
	gtk_widget_set_visible(queue_size_label, FALSE);
	gtk_box_append (GTK_BOX (box_status), queue_size_label);

	gtk_widget_set_hexpand (generate_btn, TRUE);
	gtk_box_append (GTK_BOX (box_generation), generate_btn);

	box_stop_buttons = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (box_stop_buttons), TRUE);
	gtk_box_append (GTK_BOX (box_generation), box_stop_buttons);

	sd_halt_btn = gtk_button_new_with_label ("Stop Current");
	gtk_widget_add_css_class(sd_halt_btn, "custom_btn");
	gtk_widget_set_focusable(sd_halt_btn, FALSE);
	gtk_widget_set_hexpand (sd_halt_btn, TRUE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(sd_halt_btn), "Stops the current generation.");
	g_signal_connect (sd_halt_btn, "clicked", G_CALLBACK (kill_stable_diffusion_process), app_data);
	gtk_widget_set_sensitive(GTK_WIDGET(sd_halt_btn), FALSE);
	gtk_box_append (GTK_BOX (box_stop_buttons), sd_halt_btn);

	cancel_all_btn = gtk_button_new_with_label ("Cancel All Jobs");
	gtk_widget_add_css_class(cancel_all_btn, "custom_btn");
	gtk_widget_set_focusable(cancel_all_btn, FALSE);
	gtk_widget_set_hexpand (cancel_all_btn, TRUE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(cancel_all_btn), "Cancel all active and queued generations.");
	gtk_widget_set_sensitive(GTK_WIDGET(cancel_all_btn), FALSE);
	gtk_box_append (GTK_BOX (box_stop_buttons), cancel_all_btn);

	//Set Preview Image Box
	boxr_img = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);
	gtk_box_set_homogeneous (GTK_BOX (boxr_img), TRUE);
	gtk_widget_set_hexpand (boxr_img, TRUE);
	gtk_widget_set_vexpand (boxr_img, TRUE);
	
	preview_box_hover_d = g_new0(PreviewBoxHoverData, 1);
	preview_box_hover_d->preview_d = preview_d;
	
	preview_box_hover = gtk_event_controller_motion_new ();
	g_signal_connect (preview_box_hover, "enter", G_CALLBACK (on_preview_widget_enter), preview_box_hover_d);
	g_signal_connect (preview_box_hover, "leave", G_CALLBACK (on_preview_widget_leave), preview_box_hover_d);
	gtk_widget_add_controller (boxr_img, preview_box_hover);

	main_win_key_press = gtk_event_controller_key_new ();
	gtk_event_controller_set_propagation_phase(main_win_key_press, GTK_PHASE_CAPTURE);
	g_signal_connect (main_win_key_press, "key-pressed", G_CALLBACK (on_main_win_key_pressed), preview_box_hover_d);
	gtk_widget_add_controller (win, main_win_key_press);
	
	preview_box_scroll_d = g_new0(PreviewBoxScrollData, 1);
	preview_box_scroll_d->preview_d = preview_d;
	
	preview_box_scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_VERTICAL | GTK_EVENT_CONTROLLER_SCROLL_DISCRETE);
	g_signal_connect (preview_box_scroll, "scroll", G_CALLBACK (on_preview_box_scroll), preview_box_scroll_d);
	g_signal_connect (boxr_img, "destroy", G_CALLBACK (on_boxr_img_destroy), preview_box_scroll_d);
	g_signal_connect (boxr_img, "destroy", G_CALLBACK (on_boxr_img_hover_destroy), preview_box_hover_d);
	gtk_widget_add_controller (boxr_img, preview_box_scroll);
	
	gtk_box_append (GTK_BOX (box_right), boxr_img);

	boxr_img_overlay = gtk_overlay_new();
	gtk_widget_set_hexpand(boxr_img_overlay, TRUE);
	gtk_widget_set_vexpand(boxr_img_overlay, TRUE);
	gtk_box_append(GTK_BOX(boxr_img), boxr_img_overlay);
	
	if (app_data->preview_image_files->len > 0) {
		preview_img = gtk_picture_new_for_filename
		(g_ptr_array_index(app_data->preview_image_files, app_data->preview_image_index));
	} else {
		g_printerr("No images in 'outputs' directory.\n");
		preview_img = gtk_picture_new_for_filename
		(DEFAULT_IMG_PATH);
	}
	gtk_picture_set_content_fit(GTK_PICTURE(preview_img), GTK_CONTENT_FIT_CONTAIN);
	gtk_overlay_set_child(GTK_OVERLAY(boxr_img_overlay), preview_img);

	// Preview Info Widgets
	preview_info_overlay_box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, ZERO_SPACING);
	gtk_widget_set_halign(preview_info_overlay_box, GTK_ALIGN_END);
	gtk_widget_set_valign(preview_info_overlay_box, GTK_ALIGN_FILL);
	gtk_overlay_add_overlay(GTK_OVERLAY(boxr_img_overlay), preview_info_overlay_box);
	gtk_overlay_set_clip_overlay(GTK_OVERLAY(boxr_img_overlay), preview_info_overlay_box, TRUE);

	preview_info_btn = gtk_button_new_from_icon_name("dialog-information-symbolic");
	gtk_widget_add_css_class(preview_info_btn, "custom_btn");
	gtk_widget_set_focusable(preview_info_btn, FALSE);
	gtk_widget_set_tooltip_text(preview_info_btn, "Show image metadata.");
	gtk_widget_set_valign(preview_info_btn, GTK_ALIGN_END);
	gtk_widget_set_margin_bottom(preview_info_btn, MEDIUM_SPACING);
	gtk_widget_set_margin_end(preview_info_btn, MEDIUM_SPACING);
	gtk_box_append(GTK_BOX(preview_info_overlay_box), preview_info_btn);

	preview_info_revealer = gtk_revealer_new();
	gtk_revealer_set_transition_type(GTK_REVEALER(preview_info_revealer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_LEFT);
	gtk_revealer_set_transition_duration(GTK_REVEALER(preview_info_revealer), 250);
	gtk_revealer_set_reveal_child(GTK_REVEALER(preview_info_revealer), FALSE);
	gtk_widget_set_valign(preview_info_revealer, GTK_ALIGN_FILL);
	gtk_box_append(GTK_BOX(preview_info_overlay_box), preview_info_revealer);

	preview_info_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, MEDIUM_SPACING);
	gtk_widget_add_css_class(preview_info_box, "left_box");
	gtk_widget_add_css_class(preview_info_box, "inner_box");
	gtk_widget_set_size_request(preview_info_box, 420, -1);
	gtk_widget_set_vexpand(preview_info_box, TRUE);
	gtk_widget_set_margin_top(preview_info_box, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(preview_info_box, MEDIUM_SPACING);
	gtk_widget_set_margin_end(preview_info_box, MEDIUM_SPACING);

	preview_info_scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
	g_signal_connect(preview_info_scroll, "scroll", G_CALLBACK(on_preview_info_scroll), NULL);
	gtk_widget_add_controller(preview_info_box, preview_info_scroll);

	preview_info_load_btn = gtk_button_new_with_label("Load Metadata");
	gtk_widget_add_css_class(preview_info_load_btn, "custom_btn");
	gtk_widget_set_tooltip_text(preview_info_load_btn, "Load prompt and generation parameters from the displayed image.");
	gtk_widget_set_margin_top(preview_info_load_btn, MEDIUM_SPACING);
	gtk_widget_set_margin_start(preview_info_load_btn, MEDIUM_SPACING);
	gtk_widget_set_margin_end(preview_info_load_btn, MEDIUM_SPACING);
	gtk_box_append(GTK_BOX(preview_info_box), preview_info_load_btn);

	preview_info_scr = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(preview_info_scr), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(preview_info_scr, TRUE);
	gtk_widget_set_margin_bottom(preview_info_scr, MEDIUM_SPACING);

	preview_info_list_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, LARGE_SPACING);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(preview_info_scr), preview_info_list_box);
	gtk_box_append(GTK_BOX(preview_info_box), preview_info_scr);

	gtk_revealer_set_child(GTK_REVEALER(preview_info_revealer), preview_info_box);
	g_object_set_data(G_OBJECT(preview_info_revealer), "toggle-btn", preview_info_btn);
	g_signal_connect(preview_info_btn, "clicked", G_CALLBACK(toggle_preview_info_panel), preview_info_revealer);

	preview_box_hover_d->preview_info_revealer = preview_info_revealer;
	g_object_add_weak_pointer(G_OBJECT(preview_info_revealer), (gpointer *)&preview_box_hover_d->preview_info_revealer);

	preview_img_click = gtk_gesture_click_new();
	gtk_gesture_single_set_button(GTK_GESTURE_SINGLE(preview_img_click), GDK_BUTTON_PRIMARY);
	g_signal_connect(preview_img_click, "pressed", G_CALLBACK(on_preview_img_clicked), preview_box_hover_d);
	gtk_widget_add_controller(boxr_img_overlay, GTK_EVENT_CONTROLLER(preview_img_click));
	
	//Set Box Right Button bar bottom
	boxr_bottom_bar = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, ZERO_SPACING);
	gtk_widget_add_css_class(boxr_bottom_bar, "left_box");
	gtk_box_set_homogeneous (GTK_BOX (boxr_bottom_bar), TRUE);
	gtk_box_append (GTK_BOX (box_right), boxr_bottom_bar);
	
	//Set Box Right Button Bar Left Box
	boxr_bottom_left_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_add_css_class(boxr_bottom_left_box, "left_box");
	gtk_box_set_homogeneous (GTK_BOX (boxr_bottom_left_box), TRUE);
	gtk_box_append (GTK_BOX (boxr_bottom_bar), boxr_bottom_left_box);

	// Show Gallery Buttoin
	gallery_img_button = gtk_button_new_from_icon_name("view-grid-symbolic");
	gtk_widget_add_css_class(gallery_img_button, "custom_btn");
	gtk_widget_set_focusable(gallery_img_button, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(gallery_img_button), "Show image gallery.");
	gtk_widget_set_size_request(GTK_WIDGET(gallery_img_button), 60, -1);
	gtk_box_append(GTK_BOX(boxr_bottom_left_box), gallery_img_button);
	
	//Previous Img Button
	prev_img_button = gtk_button_new_from_icon_name ("go-previous-symbolic");
	gtk_widget_add_css_class(prev_img_button, "custom_btn");
	gtk_widget_set_focusable(prev_img_button, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(prev_img_button), "Previous Image.");
	gtk_widget_set_size_request(GTK_WIDGET(prev_img_button), 60, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_left_box), prev_img_button);
	
	//Next Img Button
	next_img_button = gtk_button_new_from_icon_name ("go-next-symbolic");
	gtk_widget_add_css_class(next_img_button, "custom_btn");
	gtk_widget_set_focusable(next_img_button, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(next_img_button), "Next Image.");
	gtk_widget_set_size_request(GTK_WIDGET(next_img_button), 60, -1);
	gtk_box_append(GTK_BOX(boxr_bottom_left_box), next_img_button);
	
	//Img index label
	img_index_label = gtk_label_new (app_data->preview_label_string->str);
	gtk_widget_set_size_request(GTK_WIDGET(img_index_label), 120, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_bar), img_index_label);
	
	//Set Box Right Button Bar Right Box
	boxr_bottom_right_box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, SMALL_SPACING);
	gtk_widget_add_css_class(boxr_bottom_right_box, "left_box");
	gtk_box_set_homogeneous (GTK_BOX (boxr_bottom_right_box), TRUE);
	gtk_box_append (GTK_BOX (boxr_bottom_bar), boxr_bottom_right_box);

	// Copy info to clipboard	
	copy_info_to_clipboard_btn = gtk_menu_button_new();
	gtk_widget_add_css_class(copy_info_to_clipboard_btn, "custom_menu_btn");
	gtk_menu_button_set_icon_name(GTK_MENU_BUTTON(copy_info_to_clipboard_btn), "edit-copy-symbolic");
	gtk_widget_set_tooltip_text(GTK_WIDGET(copy_info_to_clipboard_btn),
	"Copy generation information, including prompts and generation settings, to the clipboard.");
	gtk_box_append(GTK_BOX (boxr_bottom_right_box), copy_info_to_clipboard_btn);

	copy_opts_popover = gtk_popover_new();
	gtk_widget_set_halign(copy_opts_popover, GTK_ALIGN_START);
	gtk_widget_set_valign(copy_opts_popover, GTK_ALIGN_START);

	copy_opts_box = gtk_box_new (GTK_ORIENTATION_VERTICAL, SMALL_SPACING);

	copy_all_info_btn = gtk_button_new_with_label ("Copy All");
	gtk_widget_add_css_class(copy_all_info_btn, "custom_btn");
	gtk_box_append(GTK_BOX(copy_opts_box), copy_all_info_btn);

	copy_pp_btn = gtk_button_new_with_label ("Copy Positive Prompt");
	gtk_widget_add_css_class(copy_pp_btn, "custom_btn");
	gtk_box_append(GTK_BOX(copy_opts_box), copy_pp_btn);

	copy_np_btn = gtk_button_new_with_label ("Copy Negative Prompt");
	gtk_widget_add_css_class(copy_np_btn, "custom_btn");
	gtk_box_append(GTK_BOX(copy_opts_box), copy_np_btn);

	gtk_popover_set_child(GTK_POPOVER(copy_opts_popover), copy_opts_box);
	gtk_menu_button_set_popover(GTK_MENU_BUTTON(copy_info_to_clipboard_btn), copy_opts_popover);

	//Load info from current preview image
	load_from_current_btn = gtk_button_new_from_icon_name ("insert-image-symbolic");
	gtk_widget_add_css_class(load_from_current_btn, "custom_btn");
	gtk_widget_set_focusable(load_from_current_btn, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(load_from_current_btn), "Load prompt and generation parameters from the displayed image.");
	gtk_widget_set_size_request(GTK_WIDGET(load_from_current_btn), 48, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_right_box), load_from_current_btn);
	
	//Set img2img file from current preview image
	set_img2img_from_preview_btn = gtk_button_new_from_icon_name ("x-office-drawing-symbolic");
	gtk_widget_add_css_class(set_img2img_from_preview_btn, "custom_btn");
	gtk_widget_set_focusable(set_img2img_from_preview_btn, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(set_img2img_from_preview_btn),
	"Set the current preview image as the template for img2img/ControlNet processing.");
	gtk_widget_set_size_request(GTK_WIDGET(set_img2img_from_preview_btn), 48, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_right_box), set_img2img_from_preview_btn);

	//Add Img to favorites list
	add_favorite_btn = gtk_button_new_from_icon_name ("starred-symbolic");
	gtk_widget_add_css_class(add_favorite_btn, "custom_btn");
	gtk_widget_set_focusable(add_favorite_btn, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(add_favorite_btn), "Add the displayed image to favorites.");
	gtk_widget_set_size_request(GTK_WIDGET(add_favorite_btn), 48, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_right_box), add_favorite_btn);

	//Hide Img Button
	hide_img_btn = gtk_button_new_from_icon_name ("view-reveal-symbolic");
	gtk_widget_add_css_class(hide_img_btn, "custom_btn");
	gtk_widget_set_focusable(hide_img_btn, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(hide_img_btn), "Toggle displayed image visibility.");
	gtk_widget_set_size_request(GTK_WIDGET(hide_img_btn), 48, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_right_box), hide_img_btn);

	//Send Img to system trash Button
	to_trash_btn = gtk_button_new_from_icon_name ("edit-delete-symbolic");
	gtk_widget_add_css_class(to_trash_btn, "custom_btn");
	gtk_widget_set_focusable(to_trash_btn, FALSE);
	gtk_widget_set_tooltip_text(GTK_WIDGET(to_trash_btn), "Move to Trash (can be restored).");
	gtk_widget_set_size_request(GTK_WIDGET(to_trash_btn), 48, -1);
	gtk_box_append (GTK_BOX (boxr_bottom_right_box), to_trash_btn);

	//Load prompts
	load_prompt_text(detector_pos_tb, NULL, lora_dd, embedding_dd, ".cache/detector_pp_cache", DETECTOR_POSITIVE_PROMPT, 0);
	load_prompt_text(detector_neg_tb, NULL, lora_dd, embedding_dd, ".cache/detector_np_cache", DETECTOR_NEGATIVE_PROMPT, 1);
	load_prompt_text(pos_tb, box_model_adapters_cards, lora_dd, embedding_dd, ".cache/pp_cache", POSITIVE_PROMPT, 0);
	load_prompt_text(neg_tb, box_model_adapters_cards, lora_dd, embedding_dd, ".cache/np_cache", NEGATIVE_PROMPT, 1);

	reload_d = g_new0 (ReloadDropDownData, 1);
	reload_d->app = app;
	reload_d->checkpoint_dd = checkpoint_dd;
	reload_d->detector_dd = detector_dd;
	reload_d->vae_dd = vae_dd;
	reload_d->cnet_dd = cnet_dd;
	reload_d->upscaler_dd = upscaler_dd;
	reload_d->clip_l_dd = clip_l_dd;
	reload_d->clip_g_dd = clip_g_dd;
	reload_d->text_enc_dd = text_enc_dd;
	reload_d->llm_vision_dd = llm_vision_dd;
	reload_d->tokenizer_dd = tokenizer_dd;
	reload_d->lora_dd = lora_dd;
	reload_d->embedding_dd = embedding_dd;
	g_signal_connect (reload_btn, "clicked", G_CALLBACK (reload_dropdown), reload_d);
	g_signal_connect (reload_btn, "destroy", G_CALLBACK (on_reload_btn_destroy), reload_d);

	swap_dimensions_d = g_new0(SwapDimensionsData, 1);
	swap_dimensions_d->height_dd = height_dd;
	swap_dimensions_d->width_dd = width_dd;
	g_signal_connect(gesture_width_dd, "pressed", G_CALLBACK(swap_dimensions_cb), swap_dimensions_d);
	g_signal_connect(gesture_height_dd, "pressed", G_CALLBACK(swap_dimensions_cb), swap_dimensions_d);
	g_signal_connect (height_dd, "destroy", G_CALLBACK (on_swap_dimensions_btn_destroy), swap_dimensions_d);

	reset_d = g_new0 (ResetCbData, 1);
	reset_d->detector_pos_tb = detector_pos_tb;
	reset_d->detector_neg_tb = detector_neg_tb;
	reset_d->pos_tb = pos_tb;
	reset_d->neg_tb = neg_tb;
	reset_d->box_model_adapters_cards = box_model_adapters_cards;
	reset_d->checkpoint_dd = checkpoint_dd;
	reset_d->checkpoint_family_dd = checkpoint_family_dd;
	reset_d->detector_dd = detector_dd;
	reset_d->vae_dd = vae_dd;
	reset_d->cnet_dd = cnet_dd;
	reset_d->upscaler_dd = upscaler_dd;
	reset_d->clip_l_dd = clip_l_dd;
	reset_d->clip_g_dd = clip_g_dd;
	reset_d->text_enc_dd = text_enc_dd;
	reset_d->llm_vision_dd = llm_vision_dd;
	reset_d->tokenizer_dd = tokenizer_dd;
	reset_d->cfg_spin = cfg_spin;
	reset_d->cnet_strength_spin = cnet_strength_spin;
	reset_d->flow_shift_spin = flow_shift_spin;
	reset_d->denoise_spin = denoise_spin;
	reset_d->clip_skip_spin = clip_skip_spin;
	reset_d->seed_entry = seed_entry;
	reset_d->upscale_passes_spin = upscale_passes_spin;
	reset_d->lora_dd = lora_dd;
	reset_d->embedding_dd = embedding_dd;
	reset_d->sampler_dd = sampler_dd;
	reset_d->scheduler_dd = scheduler_dd;
	reset_d->width_dd = width_dd;
	reset_d->height_dd = height_dd;
	reset_d->hires_upscaler_dd = hires_upscaler_dd;
	reset_d->detector_confidence_spin = detector_confidence_spin;
	reset_d->detector_denoise_spin = detector_denoise_spin;
	reset_d->detector_inpaint_padding_spin = detector_inpaint_padding_spin;
	reset_d->detector_inpaint_size_spin = detector_inpaint_size_spin;
	reset_d->detector_input_size_spin = detector_input_size_spin;
	reset_d->detector_mask_blur_spin = detector_mask_blur_spin;
	reset_d->hires_scale_spin = hires_scale_spin;
	reset_d->hires_steps_spin = hires_steps_spin;
	reset_d->hires_denoise_spin = hires_denoise_spin;
	reset_d->steps_spin = steps_spin;
	reset_d->batch_count_spin = batch_count_spin;
	reset_d->kontext_check = kontext_check;
	reset_d->detector_check = detector_check;
	reset_d->inpaint_check = inpaint_check;
	reset_d->llm_check = llm_check;
	reset_d->mmap_check = mmap_check;
	reset_d->fa_auto_btn = fa_auto_btn;
	reset_d->lora_mode_auto_btn = lora_mode_auto_btn;
	reset_d->taesd_check = taesd_check;
	reset_d->update_cache_check = update_cache_check;
	reset_d->chroma_dit_mask_check = chroma_dit_mask_check;
	reset_d->qwen_zero_cond_t_check = qwen_zero_cond_t_check;
	reset_d->qwen_2_turbo_sigma_preset_check = qwen_2_turbo_sigma_preset_check;
	reset_d->verbose_check = verbose_check;
	reset_d->apply_lora_to_te_check = apply_lora_to_te_check;
	reset_d->vae_tiling_dd = vae_tiling_dd;
	reset_d->model_runtime_backend_dd = model_runtime_backend_dd;
	reset_d->model_parameter_backend_dd = model_parameter_backend_dd;
	reset_d->te_runtime_backend_dd = te_runtime_backend_dd;
	reset_d->te_parameter_backend_dd = te_parameter_backend_dd;
	reset_d->vae_runtime_backend_dd = vae_runtime_backend_dd;
	reset_d->vae_parameter_backend_dd = vae_parameter_backend_dd;
	reset_d->cnet_runtime_backend_dd = cnet_runtime_backend_dd;
	reset_d->cnet_parameter_backend_dd = cnet_parameter_backend_dd;
	reset_d->upscaler_runtime_backend_dd = upscaler_runtime_backend_dd;
	reset_d->upscaler_parameter_backend_dd = upscaler_parameter_backend_dd;
	reset_d->detector_runtime_backend_dd = detector_runtime_backend_dd;
	reset_d->detector_parameter_backend_dd = detector_parameter_backend_dd;
	g_signal_connect (reset_default_btn, "clicked", G_CALLBACK (reset_default_btn_cb), reset_d);
	g_signal_connect (reset_default_btn, "destroy", G_CALLBACK (on_reset_default_btn_destroy), reset_d);

	preview_d->hide_img_btn = hide_img_btn;
	preview_d->main_overlay = main_overlay;
	preview_d->image_widget = preview_img;
	preview_d->img_index_label = img_index_label;
	preview_d->metadata_list_box = preview_info_list_box;

	GError *empty_tex_err = NULL;
	preview_d->empty_texture = gdk_texture_new_from_filename(EMPTY_IMG_PATH, &empty_tex_err);

	if (!preview_d->empty_texture) {
		g_printerr("Failed to load placeholder: '%s' - %s\n", EMPTY_IMG_PATH, empty_tex_err ? empty_tex_err->message : "Unknown error.");
		g_clear_error(&empty_tex_err);
	}

	GError *loading_tex_err = NULL;
	preview_d->loading_texture = gdk_texture_new_from_filename(LOADING_IMG_PATH, &loading_tex_err);

	if (!preview_d->loading_texture) {
		g_printerr("Failed to load placeholder: '%s' - %s\n", LOADING_IMG_PATH, loading_tex_err ? loading_tex_err->message : "Unknown error.");
		g_clear_error(&loading_tex_err);
	}

	g_object_set_data(G_OBJECT(preview_img), "preview-data", preview_d);
	g_object_add_weak_pointer(G_OBJECT(preview_img), (gpointer *)&preview_d->image_widget);
	g_object_add_weak_pointer(G_OBJECT(preview_info_list_box), (gpointer *)&preview_d->metadata_list_box);
	update_preview_metadata(preview_d);

	preview_gallery_revealer = create_preview_gallery_panel(preview_d, gallery_img_button, preview_info_revealer);
	gtk_overlay_add_overlay(GTK_OVERLAY(boxr_img_overlay), preview_gallery_revealer);
	gtk_overlay_set_clip_overlay(GTK_OVERLAY(boxr_img_overlay), preview_gallery_revealer, TRUE);

	preview_d->gallery_revealer = preview_gallery_revealer;
	g_object_add_weak_pointer(G_OBJECT(preview_gallery_revealer), (gpointer *)&preview_d->gallery_revealer);

	preview_box_hover_d->preview_gallery_revealer = preview_gallery_revealer;
	g_object_add_weak_pointer(G_OBJECT(preview_gallery_revealer), (gpointer *)&preview_box_hover_d->preview_gallery_revealer);

	g_signal_connect (prev_img_button, "clicked", G_CALLBACK (navigate_img_prev), preview_d);
	g_signal_connect (next_img_button, "clicked", G_CALLBACK (navigate_img_next), preview_d);
	g_signal_connect (gallery_img_button, "clicked", G_CALLBACK (toggle_preview_gallery_panel), preview_gallery_revealer);
	g_signal_connect (add_favorite_btn, "clicked", G_CALLBACK (add_image_to_favorites), preview_d);
	g_signal_connect (hide_img_btn, "clicked", G_CALLBACK (hide_img_btn_cb), preview_d);
	g_signal_connect (hide_img_btn, "destroy", G_CALLBACK (on_hide_img_btn_destroy), preview_d);
	g_signal_connect (to_trash_btn, "clicked", G_CALLBACK (send_to_trash_cb), preview_d);

	manage_triggers_d = g_new0 (ManageTriggersData, 1);
	manage_triggers_d->lora_dd = lora_dd;
	manage_triggers_d->main_overlay = main_overlay;
	manage_triggers_d->win = win;
	g_signal_connect(lora_triggers_btn, "clicked", G_CALLBACK(manage_lora_triggers), manage_triggers_d);
	g_signal_connect(lora_triggers_btn, "destroy", G_CALLBACK(on_lora_triggers_btn_destroy), manage_triggers_d);

	load_png_info_d = g_new0 (LoadPNGData, 1);
	load_png_info_d->image_files = app_data->preview_image_files;
	load_png_info_d->current_image_index = &app_data->preview_image_index;
	load_png_info_d->win = win;
	load_png_info_d->main_overlay = main_overlay;
	load_png_info_d->box_model_adapters_cards = box_model_adapters_cards;
	load_png_info_d->pos_tb = pos_tb;
	load_png_info_d->neg_tb = neg_tb;
	load_png_info_d->steps_spin = steps_spin;
	load_png_info_d->batch_count_spin = batch_count_spin;
	load_png_info_d->cfg_spin = cfg_spin;
	load_png_info_d->cnet_strength_spin = cnet_strength_spin;
	load_png_info_d->denoise_spin = denoise_spin;
	load_png_info_d->flow_shift_spin = flow_shift_spin;
	load_png_info_d->clip_skip_spin = clip_skip_spin;
	load_png_info_d->seed_entry = seed_entry;
	load_png_info_d->width_dd = width_dd;
	load_png_info_d->height_dd = height_dd;
	load_png_info_d->checkpoint_dd = checkpoint_dd;
	load_png_info_d->checkpoint_family_dd = checkpoint_family_dd;
	load_png_info_d->clip_l_dd = clip_l_dd;
	load_png_info_d->clip_g_dd = clip_g_dd;
	load_png_info_d->cnet_dd = cnet_dd;
	load_png_info_d->llm_vision_dd = llm_vision_dd;
	load_png_info_d->text_enc_dd = text_enc_dd;
	load_png_info_d->tokenizer_dd = tokenizer_dd;
	load_png_info_d->upscaler_dd = upscaler_dd;
	load_png_info_d->lora_dd = lora_dd;
	load_png_info_d->embedding_dd = embedding_dd;
	load_png_info_d->vae_dd = vae_dd;
	load_png_info_d->sampler_dd = sampler_dd;
	load_png_info_d->scheduler_dd = scheduler_dd;
	load_png_info_d->hires_upscaler_dd = hires_upscaler_dd;
	load_png_info_d->hires_scale_spin = hires_scale_spin;
	load_png_info_d->hires_steps_spin = hires_steps_spin;
	load_png_info_d->hires_denoise_spin = hires_denoise_spin;
	g_signal_connect(copy_all_info_btn, "clicked", G_CALLBACK(load_from_img_preview), load_png_info_d);
	g_signal_connect(copy_pp_btn, "clicked", G_CALLBACK(load_from_img_preview), load_png_info_d);
	g_signal_connect(copy_np_btn, "clicked", G_CALLBACK(load_from_img_preview), load_png_info_d);
	g_signal_connect (load_from_img_btn, "clicked", G_CALLBACK (load_from_img_btn_cb), load_png_info_d);
	g_signal_connect (load_from_current_btn, "clicked", G_CALLBACK (load_from_img_preview), load_png_info_d);
	g_signal_connect (preview_info_load_btn, "clicked", G_CALLBACK (load_from_img_preview), load_png_info_d);
	g_signal_connect (load_from_img_btn, "destroy", G_CALLBACK (on_load_from_img_btn_destroy), load_png_info_d);
	g_signal_connect (show_favorites_btn, "clicked", G_CALLBACK (show_favorites_manager), load_png_info_d);
	
	load_img2img_file_d = g_new0 (LoadImg2ImgData, 1);
	load_img2img_file_d->win = win;
	load_img2img_file_d->img2img_visibility_toggle_btn = img2img_visibility_toggle_btn;
	load_img2img_file_d->main_overlay = main_overlay;
	load_img2img_file_d->overlay_img2img = overlay_img2img;
	load_img2img_file_d->detector_check = detector_check;
	load_img2img_file_d->inpaint_check = inpaint_check;
	load_img2img_file_d->image_wgt = preview_img2img;
	load_img2img_file_d->img2img_file_path = app_data->img2img_file_path;
	g_signal_connect (load_img2img_btn, "clicked", G_CALLBACK (load_img2img_btn_cb), load_img2img_file_d);
	g_signal_connect (clear_img2img_btn, "clicked", G_CALLBACK (clear_img2img_btn_cb), load_img2img_file_d);
	g_signal_connect (mask_img2img_btn, "clicked", G_CALLBACK (show_mask_area), load_img2img_file_d);
	g_signal_connect (clear_mask_btn, "clicked", G_CALLBACK (clear_mask_btn_cb), load_img2img_file_d);
	g_signal_connect (clear_img2img_btn, "destroy", G_CALLBACK (on_clear_img2img_btn_destroy), load_img2img_file_d);
	
	load_img2img_from_preview_d = g_new0 (LoadImg2ImgFromPreviewData, 1);
	load_img2img_from_preview_d->current_image_index = &app_data->preview_image_index;
	load_img2img_from_preview_d->image_files = app_data->preview_image_files;
	load_img2img_from_preview_d->img2img_file_path = app_data->img2img_file_path;
	load_img2img_from_preview_d->image_wgt = preview_img2img;
	load_img2img_from_preview_d->main_overlay = main_overlay;
	load_img2img_from_preview_d->img2img_visibility_toggle_btn = img2img_visibility_toggle_btn;
	load_img2img_from_preview_d->overlay_img2img = overlay_img2img;
	load_img2img_from_preview_d->inpaint_check = inpaint_check;
	g_signal_connect (set_img2img_from_preview_btn, "clicked", G_CALLBACK (set_current_preview_to_img2img), load_img2img_from_preview_d);
	g_signal_connect (set_img2img_from_preview_btn, "destroy", G_CALLBACK (on_set_img2img_from_preview_btn_destroy), load_img2img_from_preview_d);

	cancel_all_d = g_new0 (CancelAllData, 1);
	cancel_all_d->app_data = app_data;
	cancel_all_d->job_queue = app_data->job_queue;
	cancel_all_d->halt_btn = sd_halt_btn;
	cancel_all_d->queue_size_label = queue_size_label;
	g_signal_connect (cancel_all_btn, "clicked", G_CALLBACK (kill_cancel_all_btn_cb), cancel_all_d);
	g_signal_connect (cancel_all_btn, "destroy", G_CALLBACK (on_cancel_all_btn_destroy), cancel_all_d);

	gen_d = g_new0 (GenerationData, 1);
	gen_d->app_data = app_data;
	gen_d->detector_neg_p = detector_neg_tb;
	gen_d->detector_pos_p = detector_pos_tb;
	gen_d->neg_p = neg_tb;
	gen_d->pos_p = pos_tb;
	gen_d->cancel_all_btn = cancel_all_btn;
	gen_d->chroma_dit_mask_check = chroma_dit_mask_check;
	gen_d->detector_check = detector_check;
	gen_d->inpaint_check = inpaint_check;
	gen_d->kontext_check = kontext_check;
	gen_d->llm_check = llm_check;
	gen_d->mmap_check = mmap_check;
	gen_d->qwen_2_turbo_sigma_preset_check = qwen_2_turbo_sigma_preset_check;
	gen_d->qwen_zero_cond_t_check = qwen_zero_cond_t_check;
	gen_d->taesd_check = taesd_check;
	gen_d->update_cache_check = update_cache_check;
	gen_d->apply_lora_to_te_check = apply_lora_to_te_check;
	gen_d->width_dd = width_dd;
	gen_d->height_dd = height_dd;
	gen_d->sampler_dd = sampler_dd;
	gen_d->scheduler_dd = scheduler_dd;
	gen_d->hires_upscaler_dd = hires_upscaler_dd;
	gen_d->vae_tiling_dd = vae_tiling_dd;
	gen_d->model_runtime_backend_dd = model_runtime_backend_dd;
	gen_d->model_parameter_backend_dd = model_parameter_backend_dd;
	gen_d->te_runtime_backend_dd = te_runtime_backend_dd;
	gen_d->te_parameter_backend_dd = te_parameter_backend_dd;
	gen_d->vae_runtime_backend_dd = vae_runtime_backend_dd;
	gen_d->vae_parameter_backend_dd = vae_parameter_backend_dd;
	gen_d->cnet_runtime_backend_dd = cnet_runtime_backend_dd;
	gen_d->cnet_parameter_backend_dd = cnet_parameter_backend_dd;
	gen_d->upscaler_runtime_backend_dd = upscaler_runtime_backend_dd;
	gen_d->upscaler_parameter_backend_dd = upscaler_parameter_backend_dd;
	gen_d->detector_runtime_backend_dd = detector_runtime_backend_dd;
	gen_d->detector_parameter_backend_dd = detector_parameter_backend_dd;
	gen_d->detector_confidence_spin = detector_confidence_spin;
	gen_d->detector_denoise_spin = detector_denoise_spin;
	gen_d->detector_inpaint_padding_spin = detector_inpaint_padding_spin;
	gen_d->detector_inpaint_size_spin = detector_inpaint_size_spin;
	gen_d->detector_input_size_spin = detector_input_size_spin;
	gen_d->detector_mask_blur_spin = detector_mask_blur_spin;
	gen_d->generation_label = generation_label;
	gen_d->steps_spin = steps_spin;
	gen_d->batch_count_spin = batch_count_spin;
	gen_d->cfg_spin = cfg_spin;
	gen_d->denoise_spin = denoise_spin;
	gen_d->seed_entry = seed_entry;
	gen_d->clip_skip_spin = clip_skip_spin;
	gen_d->upscale_passes_spin = upscale_passes_spin;
	gen_d->cnet_strength_spin = cnet_strength_spin;
	gen_d->flow_shift_spin = flow_shift_spin;
	gen_d->hires_scale_spin = hires_scale_spin;
	gen_d->hires_steps_spin = hires_steps_spin;
	gen_d->hires_denoise_spin = hires_denoise_spin;
	gen_d->checkpoint_dd = checkpoint_dd;
	gen_d->checkpoint_family_dd = checkpoint_family_dd;
	gen_d->clip_g_dd = clip_g_dd;
	gen_d->clip_l_dd = clip_l_dd;
	gen_d->cnet_dd = cnet_dd;
	gen_d->detector_dd = detector_dd;
	gen_d->text_enc_dd = text_enc_dd;
	gen_d->llm_vision_dd = llm_vision_dd;
	gen_d->tokenizer_dd = tokenizer_dd;
	gen_d->upscaler_dd = upscaler_dd;
	gen_d->vae_dd = vae_dd;
	gen_d->halt_btn = sd_halt_btn;
	gen_d->preview_image_widget = preview_img;
	gen_d->preview_label = img_index_label;
	gen_d->preview_image_toggle_visibility_btn = hide_img_btn;
	gen_d->queue_size_label = queue_size_label;
	gen_d->box_model_adapters_cards = box_model_adapters_cards;
	gen_d->main_overlay = main_overlay;
	gen_d->win = win;
	g_signal_connect (generate_btn, "clicked", G_CALLBACK (prepare_gen_data), gen_d);
	g_signal_connect (generate_btn, "destroy", G_CALLBACK (on_generate_btn_destroy), gen_d);

	g_signal_connect (info_btn, "clicked", G_CALLBACK (show_info_message), win);
	g_signal_connect (win, "close-request", G_CALLBACK (close_app_callback), user_data);
	
	gtk_window_present (GTK_WINDOW (win));

	if (app_data->cache_items_reset) {
		show_simple_message(win,
			"Settings Changed",
			"Some dropdown items changed and were reset to defaults.\nPlease check your selected values.",
			0);
	}

	if (get_dd_item_count(GTK_DROP_DOWN(checkpoint_dd)) <= 1) {
		show_no_models_message(win);
	}
}

int
main (int argc, char **argv)
{
	const char *sdcpp_library_commit = sd_commit();
	if (g_strcmp0(sdcpp_library_commit, SDCPP_VALIDATED_COMMIT) != 0) {
		g_error(
			"[E] stable-diffusion commit mismatch, expected: '%s' loaded: '%s'. Rebuild or reinstall so the two match.",
			SDCPP_VALIDATED_COMMIT, sdcpp_library_commit
		);
		return 1;
	}

	int a = check_create_base_dirs();
	if (a != 0) {
		return 1;
	}

	GtkApplication *app;
	AppStartData *data = g_new0 (AppStartData, 1);
	data->checkpoint_string = NULL;
	data->detector_string = NULL;
	data->vae_string = NULL;
	data->cnet_string = NULL;
	data->upscaler_string = NULL;
	data->clip_l_string = NULL;
	data->clip_g_string = NULL;
	data->text_enc_string = NULL;
	data->llm_vision_string = NULL;
	data->tokenizer_string = NULL;
	data->img2img_file_path = NULL;
	
	data->checkpoint_string = g_string_new("None");
	if (data->checkpoint_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->detector_string = g_string_new("None");
	if (data->detector_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->vae_string = g_string_new("None");
	if (data->vae_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->cnet_string = g_string_new("None");
	if (data->cnet_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->upscaler_string = g_string_new("None");
	if (data->upscaler_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->clip_l_string = g_string_new("None");
	if (data->clip_l_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->clip_g_string = g_string_new("None");
	if (data->clip_g_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->text_enc_string = g_string_new("None");
	if (data->text_enc_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->llm_vision_string = g_string_new("None");
	if (data->llm_vision_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->tokenizer_string = g_string_new("None");
	if (data->tokenizer_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->img2img_file_path = g_string_new("None");
	if (data->img2img_file_path == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->preview_label_string = g_string_new("0 / 0");
	if (data->preview_label_string == NULL) {
		g_error("Failed to allocate GString.");
		return 1;
	}
	
	data->preview_image_files = g_ptr_array_new_full(1, g_free);
	if (data->preview_image_files == NULL) {
		g_error("Failed to allocate GPtrArray.");
		return 1;
	}

	g_mutex_init(&data->progress_mutex);
	init_sd_logging(data);
	data->preview_image_index = 0;

	data->job_queue = g_queue_new();
	data->is_generating = FALSE;
	
	int s;

	app = gtk_application_new ("com.github.LuizAlcantara.NeuralPixel", G_APPLICATION_NON_UNIQUE);
	g_signal_connect (app, "activate", G_CALLBACK (app_activate), data);
	s = g_application_run (G_APPLICATION (app), argc, argv);
	if (data != NULL) {
		g_free(data);
	}
	g_object_unref (app);
	return s;
}

