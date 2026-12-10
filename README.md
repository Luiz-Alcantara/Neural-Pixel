<div align="center">

# Neural-Pixel
[![Ask DeepWiki](https://img.shields.io/badge/Ask-DeepWiki-blue)](https://deepwiki.com/Luiz-Alcantara/Neural-Pixel)
[![Download](https://img.shields.io/github/downloads/Luiz-Alcantara/Neural-Pixel/total.svg)](https://github.com/Luiz-Alcantara/Neural-Pixel/releases/latest)
[![Donate](https://img.shields.io/badge/Donate-PayPal-blue.svg)](https://www.paypal.com/donate/?hosted_button_id=G29L2QHNWDJHJ)
[![Pixiv](https://img.shields.io/badge/Join-Pixiv-blue.svg)](https://www.pixiv.net/users/130179113)
[![X/Twitter](https://img.shields.io/badge/Join-X-red.svg)](https://x.com/NeuralPixel_AI)

**A simple GUI wrapper for stable-diffusion.cpp written using C and GTK 4.**
![Screenshot1](https://github.com/Luiz-Alcantara/Neural-Pixel/blob/main/assets/screenshots/img1.png?raw=true)
</div>

Neural Pixel is a fast, Vulkan-powered image generation tool that runs on almost any GPU from 2014+ (requires at least 2GB VRAM for SD 1.5 or 3GB for SDXL). Skip the CUDA/ROCm headache and Python dependency hell, Neural Pixel is simple, portable, and high-performing!

> [!IMPORTANT]
> **This app uses a pinned version of stable-diffusion.cpp.**
> The validated commit is [`5dcfa79`](https://github.com/leejet/stable-diffusion.cpp/releases/tag/master-1104-5dcfa79).
> I update it manually, roughly every 1–2 months, after testing.
> Newer `sd.cpp` commits are **not** supported until I validate them.

## Compatibility

- Neural Pixel supports leading image generation models such as SDXL and FLUX, plus a broad range of community models, extensions, and runtimes.
- For more information about `ADetailer` and how to convert the files, check [this](https://github.com/leejet/stable-diffusion.cpp/blob/master/docs/models/adetailer.md).
- By default, the release ZIP packages include support for Vulkan and CPU inference only.
- No video support at the moment.
- See [docs](./docs/compatibility.md) for the full list of supported models, features, formats, platforms, and backends.

## Spell Checker

Neural Pixel includes English-only spell-checking support. Standard dictionaries aren't effective for this application because they lack the specific vocabulary used by popular image-generation models like SDXL, Illustrious, or Anima.

To solve this, I built a custom dictionary tailored specifically for image prompts. It includes the 10k most frequently used English words, romanized personal names, geographic locations, brands, foods, animals, photography and lighting terms, and a massive collection of Danbooru tags.

Even with newer models that use LLM text encoders (like Flux), English prompts remain recommended for the most accurate and consistent results.

#### To disable spell checking, simply remove or rename the `dictionary.txt` file located in the `resources` folder.

## Linux Setup & Running

### 1. Requirements
- OS: Linux kernel >= 5.14 (Tested on RHEL 9, Fedora 42, and Arch).
- Dependencies: GTK >= 4.12, libpng, zlib.
- Vulkan backend (Optional): Vulkan driver/loader/tools & >= 2GB of VRAM.

### 2. How to Run
- Download the [![Linux bundle](https://img.shields.io/badge/Linux-v0.10.1-orange?style=flat-square&logo=linux)](https://github.com/Luiz-Alcantara/Neural-Pixel/releases/download/v0.10.1/NeuralPixel-Linux_v0.10.1.zip)
- Extract the archive and execute the `run_neural_pixel` file.
- Tip: For debugging, launch from a terminal and enable Terminal Verbose under Extra Options.

## Windows Setup & Running
### 1. Requirements
- Microsoft Visual C++ Redistributable latest: [vc_redist](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist?view=msvc-170).
- A GPU or iGPU with at least 2GB of VRAM for Vulkan.

### 2. How to Run
- Download the [![Windows bundle](https://img.shields.io/badge/Windows-v0.10.1-blue?style=flat-square&logo=windows)](https://github.com/Luiz-Alcantara/Neural-Pixel/releases/download/v0.10.1/NeuralPixel-Windows_v0.10.1.zip)
- Extract the archive and execute the `neural_pixel.bat` file.

## Recommended checkpoints

- Due to hardware limitations, I used `q5_1` quantization and the DMD2 speed LoRA (0.7 weight) to generate these examples. The `Sam semi-realistic` model is the only exception, as it has the LoRA built-in. If you use the base model, your results may differ slightly.

> [!WARNING]
> The links to get the models may display NSFW, mature, or suggestive preview images. Viewer discretion is advised.

<table>
	<thead>
		<tr>
			<th><a href="https://civitai.red/models/24149/mistoonanime?modelVersionId=1540184" target="_blank" rel="noopener noreferrer">Mistoon NAI</a></th>
			<th><a href="https://civitai.red/models/941345/hoseki-lustrousmix-anima-v10?modelVersionId=2182820" target="_blank" rel="noopener noreferrer">Hoseki V2</a></th>
			<th><a href="https://civitai.red/models/1456548/dixar?modelVersionId=2598560" target="_blank" rel="noopener noreferrer">Dixar 4: DG</a></th>
			<th><a href="https://civitai.red/models/1876119/sam-semi-realistic?modelVersionId=2123506" target="_blank" rel="noopener noreferrer">Sam semi. V1</a></th>
		</tr>
	</thead>
	<tbody>
		<tr>
			<td width="25%"><img src="./assets/examples/mistoon_01.webp" width="100%" alt="Model A Output"></td>
			<td width="25%"><img src="./assets/examples/hoseki_01.webp" width="100%" alt="Model B Output"></td>
			<td width="25%"><img src="./assets/examples/dixar_01.webp" width="100%" alt="Model C Output"></td>
			<td width="25%"><img src="./assets/examples/samSemiRealistic_01.webp" width="100%" alt="Model D Output"></td>
		</tr>
		<tr>
			<td width="25%"><img src="./assets/examples/mistoon_02.webp" width="100%" alt="Model A Output"></td>
			<td width="25%"><img src="./assets/examples/hoseki_02.webp" width="100%" alt="Model B Output"></td>
			<td width="25%"><img src="./assets/examples/dixar_02.webp" width="100%" alt="Model C Output"></td>
			<td width="25%"><img src="./assets/examples/samSemiRealistic_02.webp" width="100%" alt="Model D Output"></td>
		</tr>
		<tr>
			<td width="25%"><img src="./assets/examples/mistoon_03.webp" width="100%" alt="Model A Output"></td>
			<td width="25%"><img src="./assets/examples/hoseki_03.webp" width="100%" alt="Model B Output"></td>
			<td width="25%"><img src="./assets/examples/dixar_03.webp" width="100%" alt="Model C Output"></td>
			<td width="25%"><img src="./assets/examples/samSemiRealistic_03.webp" width="100%" alt="Model D Output"></td>
		</tr>
	</tbody>
</table>

### Settings used
- Sampler: `Euler A` (more detail) or `LCM` (smoother/less detail)
- Scheduler: ays, exponential, or smoothstep
- Steps: 8-12

## Build (Linux)

You'll need **GTK 4** and the **libpng development libraries** installed.
Then, clone this repository using:
```
git clone https://github.com/Luiz-Alcantara/Neural-Pixel.git
```
Next, navigate into the cloned directory and run:
```
mkdir build && cd build && cmake .. && make
```

## Build (Widows)

To build on Windows follow [Windows Build](./docs/windows_build.md).

## Build Stable-Diffusion.cpp

To build sd.cpp follow the instructions on its github page: [Stable-diffusion.cpp build](https://github.com/leejet/stable-diffusion.cpp/blob/master/docs/build.md).

## To contributors

- Plain C, follow my existing code style.
- No new external dependencies.

## Credits

- This project is a GUI for [stable-diffusion.cpp](https://github.com/leejet/stable-diffusion.cpp).

## Donations

### Crypto

Coins | Addresses
--- | ---
BTC | bc1qhxxgy52s2ps9j2gyzfxtykccrrpkzpu9uvnhhe
LTC | ltc1q6h2y3wtcyqa3hsuzprjyt83sa7jkc4y2asl3q5
