// constants.c
#include <stdio.h>
#include "constants.h"

const char* APP_NAME_VERSION = "Neural Pixel v0.11.3";
const char* SDCPP_VALIDATED_COMMIT = "91cca69";
const char* APP_AUTHOR = "Copyright © 2024-2026, Luiz Alcantara";
const char* APP_DESC = "\nA free and simple GTK4 frontend for stable-diffusion.cpp";
const char* APP_DESC2 = "This application includes 'stable-diffusion.cpp'\n created by @leejet";
const char* APP_MSG_01 = "No model checkpoints were found. To generate images,\nadd at least one checkpoint model to:\n'.../models/checkpoints'\n\nYou can download compatible models from:";
const char* APP_MSG_02 = "After copying the model files into the folder,\nclick the '↻' button in the toolbar to load them.";
const char* ADETAILER_DESC_01 = "ADetailer automatically detects and refines faces, eyes, hands, and other areas using inpainting.\n\nThe detail pass reuses your standard image-generation settings, including prompt, CFG scale,\ndenoise strength, dimensions, sampling settings, seed, steps, and model configuration.\n\nCurrently, only YOLOv8 detection models are supported, and models must be converted\nto .safetensors format before use. For more info, click the link below.";
const char* ADETAILER_DESC_02 = "Detection models (.safetensors) should be placed in the 'models/detectors' directory,\nrelative to the app folder.";
const char* ADETAILER_INFO_URL = "https://github.com/leejet/stable-diffusion.cpp/blob/master/docs/adetailer.md";
const char* CIVARCHIVE_URL = "https://civitaiarchive.com";
const char* CIVITAI_URL = "https://civitai.com";
const char* DONATE_URL = "https://ko-fi.com/luiz_alcantara";
const char* HUGGINGFACE_URL = "https://huggingface.co";
const char* NP_GITHUB = "https://github.com/Luiz-Alcantara/Neural-Pixel";
const char* SDCPP_GITHUB = "https://github.com/leejet/stable-diffusion.cpp";

const char* CACHE_PATH = "./.cache";
const char* FAVORITES_PATH = ".cache/favorites";
const char* LORA_TRIGGERS_PATH = "./.lora_triggers";
const char* MODELS_PATH = "./models";
const char* CHECKPOINTS_PATH = "./models/checkpoints";
const char* CLIPS_PATH = "./models/clips";
const char* CONTROLNET_PATH = "./models/controlnet";
const char* DETECTOR_PATH = "./models/detectors";
const char* EMBEDDINGS_PATH = "./models/embeddings";
const char* LORAS_PATH = "./models/loras";
const char* TEXT_ENCODERS_PATH = "./models/text_encoders";
const char* LLM_VISION_PATH = "./models/llm_vision";
const char* TOKENIZER_PATH = "./models/tokenizer";
const char* UNET_PATH = "./models/unet";
const char* UPSCALES_PATH = "./models/upscale_models";
const char* VAES_PATH = "./models/vae";
const char* OUTPUTS_PATH = "./outputs";


const char* LIST_RESOLUTIONS_STR[] = {"64", "128", "192", "256", "320", "384", "448", "512", "576", "640", "704", "768", "832", "896", "960", "1024", "1088", "1152", "1216", "1280", "1344", "1408", "1472", "1536", "1600", "1664", "1728", "1792", "1856", "1920", "1984", "2048", "2112", "2176", "2240", "2304", "2368", "2432", "2496", "2560", "2624", "2688", "2752", "2816", "2880", "2944", "3008", "3072", "3136", "3200", "3264", "3328", "3392", "3456", "3520", "3584", "3648", "3712", "3776", "3840", "3904", "3968", "4032", "4096", NULL};
const size_t LIST_RESOLUTIONS_STR_COUNT = sizeof(LIST_RESOLUTIONS_STR) / sizeof(LIST_RESOLUTIONS_STR[0]);

const char* LIST_STEPS_STR[] = {"1", "2", "4", "8", "12", "16", "20", "24", "30", "36", "42", "50", "60", NULL};
const size_t LIST_STEPS_STR_COUNT = sizeof(LIST_STEPS_STR) / sizeof(LIST_STEPS_STR[0]);

const char* LIST_SAMPLES[] = {"ddim_trailing", "dpm++2m", "dpm++2m_sde", "dpm++2m_sde_bt", "dpm++2mv2", "dpm++2s_a", "dpm2", "er_sde", "euler", "euler_a", "euler_a_cfg_pp", "euler_cfg_pp", "heun", "ipndm", "ipndm_v", "lcm", "res_2s", "res_multistep", "tcd", NULL};
const size_t LIST_SAMPLES_COUNT = sizeof(LIST_SAMPLES) / sizeof(LIST_SAMPLES[0]);

const char* LIST_SCHEDULES[] = {"ays", "beta", "bong_tangent", "discrete", "exponential", "flux", "flux2", "gits", "karras", "kl_optimal", "lcm", "logit_normal", "sgm_uniform", "simple", "smoothstep", NULL};
const size_t LIST_SCHEDULES_COUNT = sizeof(LIST_SCHEDULES) / sizeof(LIST_SCHEDULES[0]);

const char* LIST_BACKENDS[] = {"auto", "cpu", "cuda0", "cuda1", "rocm0", "rocm1", "sycl0", "sycl1", "vulkan0", "vulkan1", NULL};
const size_t LIST_BACKENDS_COUNT = sizeof(LIST_BACKENDS) / sizeof(LIST_BACKENDS[0]);

const char* LIST_VAE_TILE_SIZES[] = {"Disabled", "64x64", "128x128", "256x256", "384x384", "512x512", "640x640", "768x768", "1024x1024", NULL};
const size_t LIST_VAE_TILE_SIZES_COUNT = sizeof(LIST_VAE_TILE_SIZES) / sizeof(LIST_VAE_TILE_SIZES[0]);

const char* LIST_HIRES_UPSCALERS[] = {"Disabled", "Lanczos", "Latent", "Latent (nearest)", "Latent (antialiased)", "Nearest", NULL};
const size_t LIST_HIRES_UPSCALERS_COUNT = sizeof(LIST_HIRES_UPSCALERS) / sizeof(LIST_HIRES_UPSCALERS[0]);

const char* LIST_MODEL_FAMILIES[] = {"Anima", "Chroma", "FLUX.1", "FLUX.2", "FLUX.3", "Krea-2", "MOSS-Image", "MOSS-Image-Edit-HQ LoRA", "MOSS-Image-Edit chinoll LoRA", "Qwen Image 2.1", "Qwen Image Edit 2511", "Stable Diffusion (1.x | 2.x | XL)", "SD 3.x", "Z-Image", NULL};
const size_t LIST_MODEL_FAMILIES_COUNT = sizeof(LIST_MODEL_FAMILIES) / sizeof(LIST_MODEL_FAMILIES[0]);
 
const char* POSITIVE_PROMPT = "masterpiece, high quality, realistic, ultra-detailed, rose, red flower, dewdrops, lush green grass, soft sunlight, cozy atmosphere, (bokeh, macro shot), depth of field, blurry background, mountain in distance, ethereal, RAW photo, photo noise, film grain";
const char* NEGATIVE_PROMPT = "(worst quality, blurry, out of focus, hazy, low quality:1.4), text, watermark";
const char* DETECTOR_POSITIVE_PROMPT = "";
const char* DETECTOR_NEGATIVE_PROMPT = "";
const char* OPTIONAL_ITEMS = "None";
const char* CACHE_FILE_PATH = ".cache/np_cache.ini";
const char* PREFS_CACHE_FILE_PATH = ".cache/prefs_cache.ini";
const char* DEFAULT_IMG_PATH = "./resources/example.png";
const char* EMPTY_IMG_PATH = "./resources/empty.png";
const char* LOADING_IMG_PATH = "./resources/loading.png";
const char* SUCCESS_SOUND_PATH = "./resources/sounds/ui-success.wav";
const char* ERROR_SOUND_PATH = "./resources/sounds/ui-error.wav";
const char* MASK_IMG_PATH = ".cache/mask.png";
const int DEFAULT_BACKEND = 0;
const int DEFAULT_CHECKPOINT_FAMILY = 11;
const int DEFAULT_MODELS = 0;
const int DEFAULT_SAMPLER = 9;
const int DEFAULT_SCHEDULER = 8;
const int DEFAULT_CLIP_SKIP = 0;
const int DEFAULT_RP_UPSCALE = 1;
const int DEFAULT_N_STEPS = 20;
const int DEFAULT_HIRES_STEPS = 12;
const int DEFAULT_DETECTOR_INPAINT_PADDING = 32;
const int DEFAULT_DETECTOR_INPAINT_SIZE = 512;
const int DEFAULT_DETECTOR_INPUT_SIZE = 640;
const int DEFAULT_DETECTOR_MASK_BLUR = 4;
const int DEFAULT_BATCH_COUNT = 1;
const int DEFAULT_SIZE = 7;
const int ENABLED_OPT = 1;
const int DISABLED_OPT = 0;
const int LONGLONG_STR_SIZE = 21;
const int ZERO_SPACING = 0;
const int SMALL_SPACING = 2;
const int MEDIUM_SPACING = 6;
const int LARGE_SPACING = 12;
const int HUGE_SPACING = 24;
const int LABEL_ALIGNMENT = 3;
const int DD_STRING_LEN = 40;
const long long int DEFAULT_SEED = -1;
const double DEFAULT_CFG = 6.0;
const double DEFAULT_CNET_STRENGTH = 0.90;
const double DEFAULT_DENOISE = 0.75;
const double DEFAULT_DETECTOR_CONFIDENCE = 0.30;
const double DEFAULT_DETECTOR_DENOISE = 0.40;
const double DEFAULT_FLOW_SHIFT = 0.0;
const double DEFAULT_HIRES_SCALE = 1.50;
const double DEFAULT_HIRES_DENOISE_STR = 0.4;
