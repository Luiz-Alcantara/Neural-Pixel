#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <gtk/gtk.h>

typedef enum {
	ADAPTER_EMBEDDING = 0,
	ADAPTER_LORA = 1,
} ModelAdapterType;

typedef enum {
	POSITIVE_EMBEDDING = 0,
	NEGATIVE_EMBEDDING = 1,
} EmbeddingType;

typedef enum {
	MODEL_FAMILY_ANIMA = 0,
	MODEL_FAMILY_CHROMA = 1,
	MODEL_FAMILY_FLUX1 = 2,
	MODEL_FAMILY_FLUX2 = 3,
	MODEL_FAMILY_FLUX3 = 4,
	MODEL_FAMILY_KREA2 = 5,
	MODEL_FAMILY_MOSS_IMAGE = 6,
	MODEL_FAMILY_MOSS_IMAGE_EDIT_HQ = 7,
	MODEL_FAMILY_MOSS_IMAGE_EDIT_CHINOLL = 8,
	MODEL_FAMILY_QWEN_IMAGE_2_1 = 9,
	MODEL_FAMILY_QWEN_IMAGE_EDIT_2511 = 10,
	MODEL_FAMILY_SD = 11,
	MODEL_FAMILY_SD3 = 12,
	MODEL_FAMILY_Z_IMAGE = 13,
} ModelFamily;

extern const char* APP_NAME_VERSION;
extern const char* SDCPP_VALIDATED_COMMIT;
extern const char* APP_AUTHOR;
extern const char* APP_DESC;
extern const char* APP_DESC2;
extern const char* APP_MSG_01;
extern const char* APP_MSG_02;
extern const char* ADETAILER_DESC_01;
extern const char* ADETAILER_DESC_02;
extern const char* ADETAILER_INFO_URL;
extern const char* CIVARCHIVE_URL;
extern const char* CIVITAI_URL;
extern const char* DONATE_URL;
extern const char* HUGGINGFACE_URL;
extern const char* NP_GITHUB;
extern const char* SDCPP_GITHUB;

extern const char* CACHE_PATH;
extern const char* FAVORITES_PATH;
extern const char* LORA_TRIGGERS_PATH;
extern const char* MODELS_PATH;
extern const char* CHECKPOINTS_PATH;
extern const char* CLIPS_PATH;
extern const char* CONTROLNET_PATH;
extern const char* DETECTOR_PATH;
extern const char* EMBEDDINGS_PATH;
extern const char* LORAS_PATH;
extern const char* TEXT_ENCODERS_PATH;
extern const char* LLM_VISION_PATH;
extern const char* TOKENIZER_PATH;
extern const char* UNET_PATH;
extern const char* UPSCALES_PATH;
extern const char* VAES_PATH;
extern const char* OUTPUTS_PATH;

extern const char* LIST_RESOLUTIONS_STR[];
extern const size_t LIST_RESOLUTIONS_STR_COUNT;

extern const char* LIST_STEPS_STR[];
extern const size_t LIST_STEPS_STR_COUNT;

extern const char* LIST_SAMPLES[];
extern const size_t LIST_SAMPLES_COUNT;

extern const char* LIST_SCHEDULES[];
extern const size_t LIST_SCHEDULES_COUNT;

extern const char* LIST_BACKENDS[];
extern const size_t LIST_BACKENDS_COUNT;

extern const char* LIST_VAE_TILE_SIZES[];
extern const size_t LIST_VAE_TILE_SIZES_COUNT;

extern const char* LIST_HIRES_UPSCALERS[];
extern const size_t LIST_HIRES_UPSCALERS_COUNT;

extern const char* LIST_MODEL_FAMILIES[];
extern const size_t LIST_MODEL_FAMILIES_COUNT;

extern const char* POSITIVE_PROMPT;
extern const char* NEGATIVE_PROMPT;
extern const char* DETECTOR_POSITIVE_PROMPT;
extern const char* DETECTOR_NEGATIVE_PROMPT;
extern const char* OPTIONAL_ITEMS;
extern const char* CACHE_FILE_PATH;
extern const char* PREFS_CACHE_FILE_PATH;
extern const char* DEFAULT_IMG_PATH;
extern const char* EMPTY_IMG_PATH;
extern const char* LOADING_IMG_PATH;
extern const char* SUCCESS_SOUND_PATH;
extern const char* ERROR_SOUND_PATH;
extern const char* MASK_IMG_PATH;
extern const int DEFAULT_BACKEND;
extern const int DEFAULT_CHECKPOINT_FAMILY;
extern const int DEFAULT_MODELS;
extern const int DEFAULT_SAMPLER;
extern const int DEFAULT_SCHEDULER;
extern const int DEFAULT_CLIP_SKIP;
extern const int DEFAULT_RP_UPSCALE;
extern const int DEFAULT_N_STEPS;
extern const int DEFAULT_HIRES_STEPS;
extern const int DEFAULT_DETECTOR_INPAINT_PADDING;
extern const int DEFAULT_DETECTOR_INPAINT_SIZE;
extern const int DEFAULT_DETECTOR_INPUT_SIZE;
extern const int DEFAULT_DETECTOR_MASK_BLUR;
extern const int DEFAULT_BATCH_COUNT;
extern const int DEFAULT_SIZE;
extern const int ENABLED_OPT;
extern const int DISABLED_OPT;
extern const int LONGLONG_STR_SIZE;
extern const int ZERO_SPACING;
extern const int SMALL_SPACING;
extern const int MEDIUM_SPACING;
extern const int LARGE_SPACING;
extern const int HUGE_SPACING;
extern const int LABEL_ALIGNMENT;
extern const int DD_STRING_LEN;
extern const long long int DEFAULT_SEED;
extern const double DEFAULT_CFG;
extern const double DEFAULT_CNET_STRENGTH;
extern const double DEFAULT_DENOISE;
extern const double DEFAULT_DETECTOR_CONFIDENCE;
extern const double DEFAULT_DETECTOR_DENOISE;
extern const double DEFAULT_FLOW_SHIFT;
extern const double DEFAULT_HIRES_SCALE;
extern const double DEFAULT_HIRES_DENOISE_STR;

#endif  // CONSTANTS_H
