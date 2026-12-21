#ifndef DGL_TEMPLATES_H
#define DGL_TEMPLATES_H

#define DGL_VERSION_HEADER "# version: 0.0.0\n"

#define DGL_QWEN_TURBO_SIGMAS \
	"tensor::vector([1.0, 0.978453, 0.95418, 0.926626, 0.89508, 0.845148, 0.704534, 0.414568, 0.0])"

#define DGL_FN_FIT_REFERENCE_AREA \
	"fn sqrt_step(estimate, index, value) {\n" \
	"    return (estimate + value / estimate) / 2\n" \
	"}\n\n" \
	"fn positive_sqrt(value) {\n" \
	"    return fold(tensor::to_list(tensor::arange(0, 32)), value + 1.0, process = sqrt_step, value = value)\n" \
	"}\n\n" \
	"fn fit_reference_area(input, area, factor, mode) {\n" \
	"    shape = tensor::shape(input)\n" \
	"    width = positive_sqrt(area * shape[0] / shape[1])\n" \
	"    rounded = [math::round(width / factor) * factor, math::round(width * shape[1] / shape[0] / factor) * factor]\n" \
	"    size = tensor::maximum(tensor::vector(rounded, dtype = \"i64\"), tensor::full([2], factor, dtype = \"i64\"))\n" \
	"    return tensor::interpolate(input, size = size, mode = mode)\n" \
	"}\n\n"

#define DGL_FN_FIT_MOSS_REFERENCE \
	"fn fit_moss_reference(input) {\n" \
	"    shape = tensor::shape(input)\n" \
	"    long_edge = shape[0] + shape[1] - math::min(shape[0], shape[1])\n" \
	"    scale = math::min(1024, long_edge) / long_edge\n" \
	"    rounded = [math::round(shape[0] * scale / 16) * 16, math::round(shape[1] * scale / 16) * 16]\n" \
	"    size = tensor::maximum(tensor::vector(rounded, dtype = \"i64\"), tensor::full([2], 16, dtype = \"i64\"))\n" \
	"    return tensor::interpolate(input, size = size, mode = \"bilinear\")\n" \
	"}\n\n"

#define DGL_FN_FIT_CANVAS \
	"fn fit_canvas(input, width, height, mode) {\n" \
	"    shape = tensor::shape(input)\n" \
	"    crop_width = math::min(shape[1], math::floor(shape[2] * width / height))\n" \
	"    crop_height = math::min(shape[2], math::floor(shape[1] * height / width))\n" \
	"    start = [math::floor((shape[1] - crop_width) / 2), math::floor((shape[2] - crop_height) / 2)]\n" \
	"    cropped = tensor::crop(input, axes = [1, 2], start = start, size = [crop_width, crop_height])\n" \
	"    return tensor::interpolate(cropped, size = [width, height], axes = [1, 2], mode = mode)\n" \
	"}\n\n"

#define DGL_FN_LATENT_MASK \
	"fn latent_mask(mask, like) {\n" \
	"    shape = tensor::shape(like)\n" \
	"    w = shape[0]\n" \
	"    h = shape[1]\n" \
	"    batch = shape[3]\n" \
	"    resized = tensor::interpolate(image::to_f32(mask), size = [w, h], mode = \"nearest\")\n" \
	"    return tensor::broadcast_to(resized, [w, h, 1, batch])\n" \
	"}\n\n"

#define DGL_FN_SLICE_SIGMAS \
	"fn slice_sigmas_by_strength(sigmas, strength) {\n" \
	"    count = tensor::numel(sigmas) - 1\n" \
	"    retained = math::min(math::floor(count * strength), count)\n" \
	"    return sigmas[count - retained:]\n" \
	"}\n\n"

#define DGL_FN_Z_IMAGE_CONTROL_HINT \
	"fn z_image_control_hint(vae, image, rng) {\n" \
	"    encoded = vae_encode(vae, image, rng = rng, posterior = \"mode\")\n" \
	"    latent = vae_to_dit_latents(vae, encoded)\n" \
	"    return tensor::pad(latent, [0, 0, 0, 0, 0, 17])\n" \
	"}\n\n"

#define DGL_FN_ADETAILER_HELPERS \
	"fn dilate(mask) {\n" \
	"    return tensor::max_pool2d(mask, kernel = [4, 4], axes = [1, 2], padding_before = [2, 2], padding_after = [1, 1], pad_value = 0)\n" \
	"}\n\n" \
	"fn paste_region(canvas, patch, feather, origin, extent) {\n" \
	"    background = tensor::crop(canvas, axes = [1, 2], start = origin, size = extent)\n" \
	"    foreground = tensor::interpolate(patch, size = extent, axes = [1, 2], mode = \"bilinear\")\n" \
	"    mask = tensor::crop(feather, axes = [1, 2], start = origin, size = extent)\n" \
	"    weight = tensor::affine(tensor::cast(mask, \"f32\"), scale = 0.00392156862745098)\n" \
	"    blended = tensor::lerp(background, foreground, weight)\n" \
	"    y = origin[1]\n" \
	"    rows = tensor::crop(canvas, axes = [2], start = [y], size = [extent[1]])\n" \
	"    band = tensor::replace_slice(rows, blended, axis = 1, start = origin[0])\n" \
	"    return tensor::replace_slice(canvas, band, axis = 2, start = y)\n" \
	"}\n\n"

#define DGL_FN_RUN_UPSCALE \
	"fn run_upscale(img, pass, upscaler) {\n" \
	"    return upscale(upscaler, img)\n" \
	"}\n\n"

#endif
