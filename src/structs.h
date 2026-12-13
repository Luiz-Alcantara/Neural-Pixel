#ifndef STRUCTS_H
#define STRUCTS_H

#include <gtk/gtk.h>

typedef struct {
	GtkApplication *app;
	GString *checkpoint_string;
	GString *detector_string;
	GString *vae_string;
	GString *cnet_string;
	GString *upscaler_string;
	GString *clip_l_string;
	GString *clip_g_string;
	GString *text_enc_string;
	GString *llm_vision_string;
	GString *tokenizer_string;
	GString *preview_label_string;
	GString *img2img_file_path;
	GPtrArray *preview_image_files;
	GPtrArray *sd_cmd_array;
	GQueue *job_queue;
	gboolean is_generating;
	int sdpid;
	int checkpoint_family_index;
	int sampler_index;
	int scheduler_index;
	int w_index;
	int h_index;
	int kontext_bool;
	int detector_bool;
	int inpaint_bool;
	int llm_bool;
	int hires_upscaler_index;
	int vae_tiling_index;
	int flash_attn_value;
	int mmap_bool;
	int taesd_bool;
	int update_cache_bool;
	int sound_bool;
	int verbose_bool;
	int img2img_expanded_bool;
	int detector_pos_expanded_bool;
	int detector_neg_expanded_bool;
	int pos_expanded_bool;
	int neg_expanded_bool;
	int model_adapters_expanded_bool;
	int addons_expanded_bool;
	int extra_opts_expanded_bool;
	int chroma_dit_mask_bool;
	int qwen_zero_cond_t_bool;
	int qwen_2_turbo_sigma_preset_bool;
	int model_runtime_backend_index;
	int model_param_backend_index;
	int te_runtime_backend_index;
	int te_param_backend_index;
	int vae_runtime_backend_index;
	int vae_param_backend_index;
	int cnet_runtime_backend_index;
	int cnet_param_backend_index;
	int upscaler_runtime_backend_index;
	int upscaler_param_backend_index;
	int detector_runtime_backend_index;
	int detector_param_backend_index;
	int total_time;
	gint preview_image_index;
	gint64 seed_value;
	double cfg_value;
	double cnet_value;
	double flow_shift_value;
	double denoise_value;
	double detector_confidence_value;
	double detector_denoise_value;
	double detector_inpaint_padding_value;
	double detector_inpaint_size_value;
	double detector_input_size_value;
	double detector_mask_blur_value;
	double clip_skip_value;
	double up_repeat_value;
	double steps_value;
	double batch_count_value;
	double hires_scale_value;
	double hires_steps_value;
	double hires_denoise_value;
} AppStartData;

typedef struct {
	int *sdpid;
	GQueue *job_queue;
	GtkWidget *halt_btn;
} CancelAllData;

typedef struct {
	GString *dd_item_str;
	int req_int;
	GtkWidget *g_btn;
} DropDownModelsNameData;

typedef struct {
	int adapter_type;
	GtkWidget *box_model_adapters_cards;
} DropDownAdaptersData;

typedef struct {
	gchar *result_img_path;
	gpointer *gen_snapshot_ptr;
} EndGenerationData;

typedef struct {
	AppStartData *app_data;
	GtkTextBuffer *detector_neg_p;
	GtkTextBuffer *detector_pos_p;
	GtkTextBuffer *neg_p;
	GtkTextBuffer *pos_p;
	GtkWidget *cancel_all_btn;
	GtkWidget *chroma_dit_mask_check;
	GtkWidget *detector_check;
	GtkWidget *inpaint_check;
	GtkWidget *kontext_check;
	GtkWidget *llm_check;
	GtkWidget *mmap_check;
	GtkWidget *qwen_2_turbo_sigma_preset_check;
	GtkWidget *qwen_zero_cond_t_check;
	GtkWidget *taesd_check;
	GtkWidget *update_cache_check;
	GtkWidget *width_dd;
	GtkWidget *height_dd;
	GtkWidget *sampler_dd;
	GtkWidget *scheduler_dd;
	GtkWidget *hires_upscaler_dd;
	GtkWidget *vae_tiling_dd;
	GtkWidget *model_runtime_backend_dd;
	GtkWidget *model_parameter_backend_dd;
	GtkWidget *te_runtime_backend_dd;
	GtkWidget *te_parameter_backend_dd;
	GtkWidget *vae_runtime_backend_dd;
	GtkWidget *vae_parameter_backend_dd;
	GtkWidget *cnet_runtime_backend_dd;
	GtkWidget *cnet_parameter_backend_dd;
	GtkWidget *upscaler_runtime_backend_dd;
	GtkWidget *upscaler_parameter_backend_dd;
	GtkWidget *detector_runtime_backend_dd;
	GtkWidget *detector_parameter_backend_dd;
	GtkWidget *detector_confidence_spin;
	GtkWidget *detector_denoise_spin;
	GtkWidget *detector_inpaint_padding_spin;
	GtkWidget *detector_inpaint_size_spin;
	GtkWidget *detector_input_size_spin;
	GtkWidget *detector_mask_blur_spin;
	GtkWidget *generation_label;
	GtkWidget *steps_spin;
	GtkWidget *batch_count_spin;
	GtkWidget *cfg_spin;
	GtkWidget *denoise_spin;
	GtkWidget *seed_entry;
	GtkWidget *clip_skip_spin;
	GtkWidget *upscale_passes_spin;
	GtkWidget *cnet_strength_spin;
	GtkWidget *flow_shift_spin;
	GtkWidget *hires_scale_spin;
	GtkWidget *hires_steps_spin;
	GtkWidget *hires_denoise_spin;
	GtkWidget *checkpoint_dd;
	GtkWidget *checkpoint_family_dd;
	GtkWidget *clip_g_dd;
	GtkWidget *clip_l_dd;
	GtkWidget *cnet_dd;
	GtkWidget *detector_dd;
	GtkWidget *text_enc_dd;
	GtkWidget *llm_vision_dd;
	GtkWidget *tokenizer_dd;
	GtkWidget *upscaler_dd;
	GtkWidget *vae_dd;
	GtkWidget *halt_btn;
	GtkWidget *preview_image_widget;
	GtkWidget *preview_label;
	GtkWidget *preview_image_toggle_visibility_btn;
	GtkWidget *queue_size_label;
	GtkWidget *box_model_adapters_cards;
	GtkWidget *main_overlay;
	GtkWidget *win;
} GenerationData;

typedef struct {
	AppStartData *app_data;
	char *checkpoint_filename;
	char *clip_l_filename;
	char *clip_g_filename;
	char *cnet_filename;
	char *detector_filename;
	char *detector_negative_prompt;
	char *detector_positive_prompt;
	char *img2img_file_path;
	char *negative_adapters;
	char *negative_prompt;
	char *output_path;
	char *positive_adapters;
	char *positive_prompt;
	char *text_enc_filename;
	char *llm_vision_filename;
	char *tokenizer_filename;
	char *upscaler_filename;
	char *vae_filename;
	double cfg_scale_value;
	double cnet_strength_value;
	double flow_shift_value;
	double denoise_strength_value;
	double detector_confidence_value;
	double detector_denoise_value;
	double hires_denoise_value;
	double hires_scale_value;
	gboolean chroma_dit_mask_enabled;
	gboolean detector_enabled;
	gboolean inpaint_enabled;
	gboolean is_seed_random;
	gboolean kontext_enabled;
	gboolean llm_mode_enabled;
	gboolean mmap_enabled;
	gboolean qwen_2_turbo_sigma_preset_enabled;
	gboolean qwen_zero_cond_t_enabled;
	gboolean taesd_enabled;
	gboolean update_cache_enabled;
	gint *preview_image_index;
	GPtrArray *preview_image_files;
	GPtrArray *sd_cmd_array;
	GString *preview_label_string;
	GtkWidget *cancel_all_btn;
	GtkWidget *checkpoint_dd;
	GtkWidget *generation_label;
	GtkWidget *gen_btn;
	GtkWidget *halt_btn;
	GtkWidget *preview_image_toggle_visibility_btn;
	GtkWidget *preview_input_widget;
	GtkWidget *preview_image_widget;
	GtkWidget *preview_label;
	GtkWidget *queue_size_label;
	GtkWidget *main_overlay;
	GtkWidget *win;
	int checkpoint_family_index;
	int batch_count_value;
	int clip_skip_value;
	int cnet_param_backend_index;
	int cnet_runtime_backend_index;
	int detector_inpaint_padding_value;
	int detector_inpaint_size_value;
	int detector_input_size_value;
	int detector_mask_blur_value;
	int detector_param_backend_index;
	int detector_runtime_backend_index;
	int flash_attn_value;
	int height_index;
	int hires_steps_value;
	int hires_upscaler_index;
	int model_param_backend_index;
	int model_runtime_backend_index;
	int sampler_index;
	int scheduler_index;
	int step_count_value;
	int te_param_backend_index;
	int te_runtime_backend_index;
	int upscale_passes_value;
	int upscaler_param_backend_index;
	int upscaler_runtime_backend_index;
	int vae_param_backend_index;
	int vae_runtime_backend_index;
	int vae_tiling_index;
	int width_index;
	int *sdpid;
	gint64 seed_value;
} GenerationSnapshotData;

typedef struct {
	GtkWidget *win;
	GtkWidget *img2img_visibility_toggle_btn;
	GtkWidget *main_overlay;
	GtkWidget *overlay_img2img;
	GtkWidget *image_wgt;
	GtkWidget *detector_check;
	GtkWidget *inpaint_check;
	GString *img2img_file_path;
	GCancellable *cancellable;
} LoadImg2ImgData;

typedef struct {
	gint *current_image_index;
	GPtrArray *image_files;
	GString *img2img_file_path;
	GtkWidget *image_wgt;
	GtkWidget *img2img_visibility_toggle_btn;
	GtkWidget *main_overlay;
	GtkWidget *overlay_img2img;
	GtkWidget *detector_check;
	GtkWidget *inpaint_check;
} LoadImg2ImgFromPreviewData;

typedef struct {
	GPtrArray *image_files;
	gint *current_image_index;
	GtkWidget *win;
	GtkWidget *main_overlay;
	GtkWidget *box_model_adapters_cards;
	GtkTextBuffer *pos_tb;
	GtkTextBuffer *neg_tb;
	GtkWidget *steps_spin;
	GtkWidget *batch_count_spin;
	GtkWidget *cfg_spin;
	GtkWidget *cnet_strength_spin;
	GtkWidget *denoise_spin;
	GtkWidget *flow_shift_spin;
	GtkWidget *clip_skip_spin;
	GtkWidget *seed_entry;
	GtkWidget *width_dd;
	GtkWidget *height_dd;
	GtkWidget *checkpoint_dd;
	GtkWidget *checkpoint_family_dd;
	GtkWidget *clip_l_dd;
	GtkWidget *clip_g_dd;
	GtkWidget *cnet_dd;
	GtkWidget *llm_vision_dd;
	GtkWidget *text_enc_dd;
	GtkWidget *tokenizer_dd;
	GtkWidget *upscaler_dd;
	GtkWidget *lora_dd;
	GtkWidget *embedding_dd;
	GtkWidget *vae_dd;
	GtkWidget *sampler_dd;
	GtkWidget *scheduler_dd;
	GtkWidget *hires_upscaler_dd;
	GtkWidget *hires_scale_spin;
	GtkWidget *hires_steps_spin;
	GtkWidget *hires_denoise_spin;
	GCancellable *cancellable;
} LoadPNGData;

typedef struct {
	LoadPNGData *load_png_info_d;
	GdkTexture *empty_texture;
	GdkTexture *loading_texture;
	GtkStringList *store;
	GtkWidget *stack;
} FavoritesWindowData;

typedef struct {
	GtkWidget *lora_dd;
	GtkWidget *main_overlay;
	GtkWidget *win;
} ManageTriggersData;

typedef struct {
	GtkWidget *main_overlay;
	GtkWidget *overlay_img2img;
	GtkWidget *detector_check;
	GtkWidget *inpaint_check;
	GtkWidget *drawing_area;
	GtkWidget *brush_width_spin;
	cairo_surface_t *surface;
	double last_x;
	double last_y;
	int ref_w;
	int ref_h;
} MaskData;

typedef struct {
	char *var_str;
	const char *str_format;
} NumStrData;

typedef struct {
	gchar *keyword;
	GString *content;
} PNGTextEntry;

typedef struct {
	GPtrArray *md_entries;
} PNGMDData;

typedef struct {
	gint *current_image_index;
	GPtrArray *image_files;
	GString *img_index_string;
	GtkWidget *hide_img_btn;
	GtkWidget *main_overlay;
	GtkWidget *image_widget;
	GtkWidget *img_index_label;
	GtkWidget *metadata_list_box;
	GdkTexture *empty_texture;
	GdkTexture *loading_texture;
	GCancellable *load_cancellable;
} PreviewImageData;

typedef struct {
	int is_hovering_preview;
	PreviewImageData *preview_d;
} PreviewBoxHoverData;

typedef struct {
	int scroll_steps;
	guint debounce_id;
	PreviewImageData *preview_d;
} PreviewBoxScrollData;

typedef struct {
	GApplication* app;
	GtkWidget* checkpoint_dd;
	GtkWidget *detector_dd;
	GtkWidget* vae_dd;
	GtkWidget* cnet_dd;
	GtkWidget* upscaler_dd;
	GtkWidget* clip_l_dd;
	GtkWidget* clip_g_dd;
	GtkWidget* text_enc_dd;
	GtkWidget* llm_vision_dd;
	GtkWidget* tokenizer_dd;
	GtkWidget* lora_dd;
	GtkWidget* embedding_dd;
} ReloadDropDownData;

typedef struct {
	GtkTextBuffer *detector_pos_tb;
	GtkTextBuffer *detector_neg_tb;
	GtkTextBuffer *pos_tb;
	GtkTextBuffer *neg_tb;
	GtkWidget *box_model_adapters_cards;
	GtkWidget *checkpoint_dd;
	GtkWidget *checkpoint_family_dd;
	GtkWidget *detector_dd;
	GtkWidget *vae_dd;
	GtkWidget *cnet_dd;
	GtkWidget *upscaler_dd;
	GtkWidget *clip_l_dd;
	GtkWidget *clip_g_dd;
	GtkWidget *text_enc_dd;
	GtkWidget *llm_vision_dd;
	GtkWidget *tokenizer_dd;
	GtkWidget *cfg_spin;
	GtkWidget *cnet_strength_spin;
	GtkWidget *flow_shift_spin;
	GtkWidget *denoise_spin;
	GtkWidget *clip_skip_spin;
	GtkWidget *seed_entry;
	GtkWidget *upscale_passes_spin;
	GtkWidget *lora_dd;
	GtkWidget *embedding_dd;
	GtkWidget *sampler_dd;
	GtkWidget *scheduler_dd;
	GtkWidget *width_dd;
	GtkWidget *height_dd;
	GtkWidget *hires_upscaler_dd;
	GtkWidget *batch_count_spin;
	GtkWidget *detector_confidence_spin;
	GtkWidget *detector_denoise_spin;
	GtkWidget *detector_inpaint_padding_spin;
	GtkWidget *detector_inpaint_size_spin;
	GtkWidget *detector_input_size_spin;
	GtkWidget *detector_mask_blur_spin;
	GtkWidget *hires_scale_spin;
	GtkWidget *hires_steps_spin;
	GtkWidget *hires_denoise_spin;
	GtkWidget *steps_spin;
	GtkWidget *kontext_check;
	GtkWidget *detector_check;
	GtkWidget *inpaint_check;
	GtkWidget *llm_check;
	GtkWidget *mmap_check;
	GtkWidget *fa_auto_btn;
	GtkWidget *taesd_check;
	GtkWidget *update_cache_check;
	GtkWidget *chroma_dit_mask_check;
	GtkWidget *qwen_zero_cond_t_check;
	GtkWidget *qwen_2_turbo_sigma_preset_check;
	GtkWidget *verbose_check;
	GtkWidget *vae_tiling_dd;
	GtkWidget *model_runtime_backend_dd;
	GtkWidget *model_parameter_backend_dd;
	GtkWidget *te_runtime_backend_dd;
	GtkWidget *te_parameter_backend_dd;
	GtkWidget *vae_runtime_backend_dd;
	GtkWidget *vae_parameter_backend_dd;
	GtkWidget *cnet_runtime_backend_dd;
	GtkWidget *cnet_parameter_backend_dd;
	GtkWidget *upscaler_runtime_backend_dd;
	GtkWidget *upscaler_parameter_backend_dd;
	GtkWidget *detector_runtime_backend_dd;
	GtkWidget *detector_parameter_backend_dd;
} ResetCbData;

typedef struct {
	char *path;
	GtkTextBuffer *text_buffer;
	GtkWidget *main_overlay;
} SaveTriggersData;

typedef struct {
	char read_buffer[4096];
	int is_img2img_encoding;
	int img2img_enc_completed;
	int is_generating_latent;
	int n_current_image;
	int n_total_images;
	int gen_latent_completed;
	int is_decoding_latents;
	int n_current_latent;
	int dec_latents_completed;
	int n_current_hires;
	int is_hires_fix;
	int is_upscaling;
	int n_current_upscale;
	int *total_time;
	int *sdpid;
	int *verbose_bool;
	GtkWidget *generation_label;
	GtkWidget *button;
	GtkWidget *win;
	GInputStream *out_pipe_stream;
	GString *stdout_string;
} SDProcessOutputData;

typedef struct {
	int *verbose_bool;
	GtkWidget *win;
	int *sdpid;
	GDataInputStream *err_pipe_stream;
} SDProcessErrorData;

typedef struct {
	gchar *trashed_file_path;
	PreviewImageData *preview_d;
	GtkWidget *hide_img_btn;
} SendTrashData;

typedef struct {
	int sd_pid;
	gint stdout_fd;
	char* cmd;
	char* img_name;
	GtkButton* gen_btn;
	GtkWidget* image_widget;
	GtkWidget* show_img_btn;
	GtkWidget* halt_btn;
} StartGenData;

typedef struct {
	GtkWidget *height_dd;
	GtkWidget *width_dd;
} SwapDimensionsData;

typedef struct {
	GtkOverlay *overlay;
	GtkWidget *active_rev;
	GtkWidget *dismissing_rev;
	GtkMediaStream *media_stream;
	guint toast_timeout_id;
	guint remove_timeout_id;
} ToastNotificationData;

#endif // STRUCTS_H
