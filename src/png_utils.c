#include <glib.h>
#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <png.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <zlib.h>
#include "constants.h"
#include "file_utils.h"
#include "png_utils.h"
#include "str_utils.h"
#include "structs.h"
#include "toast_notification.h"
#include "widgets_cb.h"

#define MAX_PROPERTY_LENGTH 512

typedef enum {
	METADATA_TASK_LOAD_WIDGETS = 0,
	METADATA_TASK_COPY_ALL = 1,
	METADATA_TASK_COPY_POSITIVE = 2,
	METADATA_TASK_COPY_NEGATIVE = 3,
	METADATA_TASK_EXTRACT_FIELDS = 4
} MetadataTask;

#if GTK_CHECK_VERSION(4, 10, 0)
typedef struct {
	LoadPNGData *data;
	GCancellable *cancellable;
	GtkWidget *win;
} OpenPNGDialogContext;

typedef struct {
	LoadImg2ImgData *data;
	GCancellable *cancellable;
	GtkWidget *win;
} OpenImg2ImgDialogContext;
#endif


static void png_text_entry_free(gpointer data)
{
	PNGTextEntry *entry = data;
	if (entry != NULL) {
		g_free(entry->keyword);
		if (entry->content != NULL) g_string_free(entry->content, TRUE);
		g_free(entry);
	}
}

PNGMDData *png_metadata_new(void)
{
	PNGMDData *meta = g_new0(PNGMDData, 1);
	meta->md_entries = g_ptr_array_new_with_free_func(png_text_entry_free);
	return meta;
}

void png_metadata_free(PNGMDData *meta)
{
	if (meta != NULL) {
		if (meta->md_entries != NULL) g_ptr_array_free(meta->md_entries, TRUE);
		g_free(meta);
	}
}

static void png_metadata_add_len(PNGMDData *meta, const gchar *keyword, const gchar *content, gsize content_len)
{
	g_return_if_fail(meta != NULL);
	g_return_if_fail(meta->md_entries != NULL);
	g_return_if_fail(keyword != NULL);
	g_return_if_fail(content != NULL);

	gsize key_len = strlen(keyword);
	g_return_if_fail(key_len >= 1 && key_len <= 79);
	if (content_len > (gsize)G_MAXSSIZE) content_len = (gsize)G_MAXSSIZE;

	for (guint i = 0; i < meta->md_entries->len; i++) {
		PNGTextEntry *existing = g_ptr_array_index(meta->md_entries, i);
		if (g_strcmp0(existing->keyword, keyword) == 0) {
			g_string_truncate(existing->content, 0);
			g_string_append_len(existing->content, content, (gssize)content_len);
			return;
		}
	}

	PNGTextEntry *entry = g_new(PNGTextEntry, 1);
	entry->keyword = g_strdup(keyword);
	entry->content = g_string_new_len(content, (gssize)content_len);
	g_ptr_array_add(meta->md_entries, entry);
}

void png_metadata_add(PNGMDData *meta, const gchar *keyword, gchar *content)
{
	g_return_if_fail(content != NULL);
	png_metadata_add_len(meta, keyword, content, strlen(content));
	g_free(content);
}

static gboolean is_preserved_chunk(const gchar *chunk_type)
{
	if (((guint8)chunk_type[0] & 0x20) == 0) {
		return TRUE;
	}

	static const gchar * const allowed_ancillary[] = {
		"tRNS", "gAMA", "cHRM", "sRGB", "iCCP",
		"sBIT", "bKGD", "pHYs", "cICP", "mDCV", "cLLI"
	};

	for (gsize i = 0; i < G_N_ELEMENTS(allowed_ancillary); i++) {
		if (memcmp(chunk_type, allowed_ancillary[i], 4) == 0) return TRUE;
	}

	return FALSE;
}

static void append_be32(GByteArray *buf, guint32 val)
{
	guint32 be = GUINT32_TO_BE(val);
	g_byte_array_append(buf, (const guint8 *)&be, sizeof(be));
}

static const guint32 PNG_MAX_CHUNK_LEN = 0x7FFFFFFFu;

static gboolean calc_text_chunk_size(const PNGTextEntry *entry, gsize *chunk_size_out)
{
	if (entry == NULL || entry->keyword == NULL || entry->content == NULL) return FALSE;
	gsize key_len = strlen(entry->keyword);
	if (key_len < 1 || key_len > 79) return FALSE;

	gsize header_len = g_str_is_ascii(entry->content->str) ? 1 : 5;
	if (entry->content->len > (gsize)PNG_MAX_CHUNK_LEN - key_len - header_len) return FALSE;

	*chunk_size_out = 12 + key_len + header_len + entry->content->len;
	return TRUE;
}

static void append_text_chunk(GByteArray *buf, const gchar *keyword, const GString *text)
{
	gsize key_len = strlen(keyword);
	gboolean use_itxt = !g_str_is_ascii(text->str);
	const gchar *chunk_type = use_itxt ? "iTXt" : "tEXt";
	const guint8 header[5] = { 0, 0, 0, 0, 0 };
	guint header_len = use_itxt ? 5 : 1;
	guint32 payload_len = (guint32)(key_len + header_len + text->len);

	uLong crc = crc32(0L, Z_NULL, 0);
	crc = crc32(crc, (const Bytef *)chunk_type, 4);
	crc = crc32(crc, (const Bytef *)keyword, (uInt)key_len);
	crc = crc32(crc, (const Bytef *)header, (uInt)header_len);
	if (text->len > 0) {
		crc = crc32(crc, (const Bytef *)text->str, (uInt)text->len);
	}

	append_be32(buf, payload_len);
	g_byte_array_append(buf, (const guint8 *)chunk_type, 4);
	g_byte_array_append(buf, (const guint8 *)keyword, (guint)key_len);
	g_byte_array_append(buf, header, header_len);
	if (text->len > 0) {
		g_byte_array_append(buf, (const guint8 *)text->str, (guint)text->len);
	}
	append_be32(buf, (guint32)crc);
}

static void append_preserved_chunks_range(GByteArray *out, const gchar *raw_data, gsize start_offset, gsize end_offset)
{
	gsize offset = start_offset;
	while (offset < end_offset) {
		guint32 chunk_len_be;
		memcpy(&chunk_len_be, raw_data + offset, sizeof(chunk_len_be));
		guint32 chunk_len = GUINT32_FROM_BE(chunk_len_be);
		gsize total_chunk_size = (gsize)chunk_len + 12;
		const gchar *chunk_type = raw_data + offset + 4;

		if (is_preserved_chunk(chunk_type)) {
			g_byte_array_append(out, (const guint8 *)(raw_data + offset), (guint)total_chunk_size);
		}
		offset += total_chunk_size;
	}
}

gboolean png_metadata_save(const gchar *image_path, const PNGMDData *meta, GError **error)
{
	const guint8 png_signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};

	if (image_path == NULL || image_path[0] == '\0') {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "Invalid PNG file path");
		return FALSE;
	}

	gchar *raw_data = NULL;
	gsize raw_len = 0;
	if (!g_file_get_contents(image_path, &raw_data, &raw_len, error)) return FALSE;

	if (raw_len < sizeof(png_signature) || memcmp(raw_data, png_signature, sizeof(png_signature)) != 0) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "File is not a valid PNG: %s", image_path);
		g_free(raw_data);
		return FALSE;
	}

	gsize offset = sizeof(png_signature);
	gsize split_offset = 0;
	gsize end_offset = 0;
	gsize out_size = sizeof(png_signature);
	gboolean saw_ihdr = FALSE;
	gboolean saw_iend = FALSE;
	gboolean saw_split = FALSE;

	while (offset < raw_len) {
		if (raw_len - offset < 12) {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "Truncated PNG chunk in %s", image_path);
			g_free(raw_data);
			return FALSE;
		}

		guint32 chunk_len_be;
		memcpy(&chunk_len_be, raw_data + offset, sizeof(chunk_len_be));
		guint32 chunk_len = GUINT32_FROM_BE(chunk_len_be);

		if (chunk_len > PNG_MAX_CHUNK_LEN || (gsize)chunk_len > raw_len - offset - 12) {
			g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "Corrupt PNG chunk length in %s", image_path);
			g_free(raw_data);
			return FALSE;
		}

		gsize total_chunk_size = (gsize)chunk_len + 12;
		const gchar *chunk_type = raw_data + offset + 4;

		if (is_preserved_chunk(chunk_type)) {
			if (!saw_split && (memcmp(chunk_type, "IDAT", 4) == 0 || memcmp(chunk_type, "IEND", 4) == 0)) {
				saw_split = TRUE;
				split_offset = offset;
			}

			if (!g_size_checked_add(&out_size, out_size, total_chunk_size) || out_size > (gsize)G_MAXINT32) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "PNG file too large: %s", image_path);
				g_free(raw_data);
				return FALSE;
			}

			if (memcmp(chunk_type, "IHDR", 4) == 0) {
				saw_ihdr = TRUE;
			} else if (memcmp(chunk_type, "IEND", 4) == 0) {
				saw_iend = TRUE;
				end_offset = offset + total_chunk_size;
				break;
			}
		}
		offset += total_chunk_size;
	}

	if (!saw_ihdr || !saw_iend) {
		g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "Incomplete PNG (missing IHDR or IEND): %s", image_path);
		g_free(raw_data);
		return FALSE;
	}

	if (meta != NULL && meta->md_entries != NULL) {
		for (guint i = 0; i < meta->md_entries->len; i++) {
			const PNGTextEntry *entry = g_ptr_array_index(meta->md_entries, i);
			gsize chunk_size = 0;
			if (!calc_text_chunk_size(entry, &chunk_size) ||
			    !g_size_checked_add(&out_size, out_size, chunk_size) ||
			    out_size > (gsize)G_MAXINT32) {
				g_set_error(error, G_FILE_ERROR, G_FILE_ERROR_INVAL, "PNG metadata exceeds size limit for %s", image_path);
				g_free(raw_data);
				return FALSE;
			}
		}
	}

	GByteArray *out = g_byte_array_sized_new((guint)out_size);
	g_byte_array_append(out, png_signature, sizeof(png_signature));
	append_preserved_chunks_range(out, raw_data, sizeof(png_signature), split_offset);

	if (meta != NULL && meta->md_entries != NULL) {
		for (guint i = 0; i < meta->md_entries->len; i++) {
			const PNGTextEntry *entry = g_ptr_array_index(meta->md_entries, i);
			append_text_chunk(out, entry->keyword, entry->content);
		}
	}

	append_preserved_chunks_range(out, raw_data, split_offset, end_offset);

	gboolean ok = g_file_set_contents(image_path, (const gchar *)out->data, (gssize)out->len, error);

	g_byte_array_free(out, TRUE);
	g_free(raw_data);
	return ok;
}

int get_png_dimensions(const char *filename, uint32_t *w, uint32_t *h)
{
	if (!filename || filename[0] == '\0' || !w || !h) return -1;

	const uint8_t png_signature[8] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A};
	uint8_t header[24];

	FILE *f = g_fopen(filename, "rb");
	if (!f) {
		g_printerr("Could not open png file: '%s'\n", filename);
		return -1;
	}

	size_t read_bytes = fread(header, 1, sizeof(header), f);
	fclose(f);

	if (read_bytes != sizeof(header)) {
		g_printerr("Failed to read png header from file: '%s'\n", filename);
		return -1;
	}

	if (memcmp(header, png_signature, sizeof(png_signature)) != 0) {
		g_printerr("The file is not a png file.\n");
		return -1;
	}

	uint32_t ihdr_len = ((uint32_t)header[8] << 24) |
		((uint32_t)header[9] << 16) |
		((uint32_t)header[10] << 8) |
		(uint32_t)header[11];

	if (ihdr_len != 13 || memcmp(header + 12, "IHDR", 4) != 0) {
		g_printerr("Invalid PNG IHDR chunk in file: '%s'\n", filename);
		return -1;
	}

	uint32_t width = ((uint32_t)header[16] << 24) |
		((uint32_t)header[17] << 16) |
		((uint32_t)header[18] << 8) |
		(uint32_t)header[19];
	uint32_t height = ((uint32_t)header[20] << 24) |
		((uint32_t)header[21] << 16) |
		((uint32_t)header[22] << 8) |
		(uint32_t)header[23];

	if (width == 0 || height == 0 || width > (uint32_t)INT_MAX || height > (uint32_t)INT_MAX) {
		g_printerr("Invalid PNG dimensions (%ux%u) in file: '%s'\n", width, height, filename);
		return -1;
	}

	*w = width;
	*h = height;

	printf("Ref image dimensions: %ux%u\n", *w, *h);

	return 0;
}

GdkTexture *get_texture_from_pixbuf(GdkPixbuf *pixbuf)
{
	if (!GDK_IS_PIXBUF(pixbuf)) return NULL;

	int width = gdk_pixbuf_get_width(pixbuf);
	int height = gdk_pixbuf_get_height(pixbuf);
	int rowstride = gdk_pixbuf_get_rowstride(pixbuf);
	int n_channels = gdk_pixbuf_get_n_channels(pixbuf);
	int bits_per_sample = gdk_pixbuf_get_bits_per_sample(pixbuf);
	gboolean has_alpha = gdk_pixbuf_get_has_alpha(pixbuf);

	if (width <= 0 || height <= 0 || rowstride <= 0 || bits_per_sample != 8 ||
	gdk_pixbuf_get_colorspace(pixbuf) != GDK_COLORSPACE_RGB ||
	n_channels != (has_alpha ? 4 : 3)) {
		return NULL;
	}

	gsize row_bytes = 0;
	if (!g_size_checked_mul(&row_bytes, (gsize)width, (gsize)n_channels) || (gsize)rowstride < row_bytes) {
		return NULL;
	}

	gsize rows_offset = 0;
	gsize required_size = 0;
	if (!g_size_checked_mul(&rows_offset, (gsize)(height - 1), (gsize)rowstride) ||
	!g_size_checked_add(&required_size, rows_offset, row_bytes)) {
		return NULL;
	}

	GBytes *bytes = gdk_pixbuf_read_pixel_bytes(pixbuf);
	if (!bytes) return NULL;

	if (g_bytes_get_size(bytes) < required_size) {
		g_bytes_unref(bytes);
		return NULL;
	}

	GdkTexture *texture = gdk_memory_texture_new(
		width,
		height,
		has_alpha ? GDK_MEMORY_R8G8B8A8 : GDK_MEMORY_R8G8B8,
		bytes,
		(gsize)rowstride
	);

	g_bytes_unref(bytes);
	return texture;
}

static void copy_utf8_bounded(const char *start, size_t len, char *dest, size_t dest_size)
{
	if (!dest || dest_size == 0) return;
	if (!start) {
		dest[0] = '\0';
		return;
	}

	while (len > 0 && start[len - 1] == '\r') len--;

	if (len >= dest_size) {
		len = dest_size - 1;
		while (len > 0 && (((unsigned char)start[len]) & 0xC0) == 0x80) len--;
	}

	memcpy(dest, start, len);
	dest[len] = '\0';
}

static gboolean extract_delimited_value(const char *haystack, const char *key, const char *delims, char *out, size_t out_size)
{
	if (!haystack || !key || !delims || !out || out_size == 0) return FALSE;

	const char *ptr = strstr(haystack, key);
	if (!ptr) return FALSE;

	const char *start = ptr + strlen(key);
	size_t len = strcspn(start, delims);
	if (len == 0) return FALSE;

	copy_utf8_bounded(start, len, out, out_size);
	return out[0] != '\0';
}

static gboolean extract_quoted_value(const char *haystack, const char *key, char *out, size_t out_size)
{
	if (!haystack || !key || !out || out_size == 0) return FALSE;

	const char *ptr = strstr(haystack, key);
	if (!ptr) return FALSE;

	const char *start = ptr + strlen(key);
	size_t len = strcspn(start, "\"\r\n");
	if (len == 0 || start[len] != '"') return FALSE;

	copy_utf8_bounded(start, len, out, out_size);
	return out[0] != '\0';
}

static gboolean has_only_trailing_space(const char *s)
{
	while (*s != '\0' && g_ascii_isspace(*s)) s++;
	return *s == '\0';
}

static gboolean parse_int64_impl(const char *str, gint64 *out_val, gboolean exact)
{
	if (!str || !out_val) return FALSE;

	char *endptr = NULL;
	errno = 0;
	gint64 val = g_ascii_strtoll(str, &endptr, 10);
	if (endptr == str || errno == ERANGE) return FALSE;
	if (exact && !has_only_trailing_space(endptr)) return FALSE;

	*out_val = val;
	return TRUE;
}

static gboolean parse_int_impl(const char *str, int *out_val, gboolean exact)
{
	if (!out_val) return FALSE;
	gint64 val = 0;
	if (!parse_int64_impl(str, &val, exact) || val < INT_MIN || val > INT_MAX) return FALSE;
	*out_val = (int)val;
	return TRUE;
}

static gboolean parse_double_impl(const char *str, double *out_val, gboolean exact)
{
	if (!str || !out_val) return FALSE;

	char *endptr = NULL;
	errno = 0;
	double val = g_ascii_strtod(str, &endptr);
	if (endptr == str || errno == ERANGE || !isfinite(val)) return FALSE;
	if (exact && !has_only_trailing_space(endptr)) return FALSE;

	*out_val = val;
	return TRUE;
}

static gboolean parse_int_value(const char *str, int *out_val)
{
	return parse_int_impl(str, out_val, FALSE);
}

static gboolean parse_int64_value(const char *str, gint64 *out_val)
{
	return parse_int64_impl(str, out_val, FALSE);
}

static gboolean parse_double_value(const char *str, double *out_val)
{
	return parse_double_impl(str, out_val, FALSE);
}

static gboolean parse_int_exact(const char *str, int *out_val)
{
	return parse_int_impl(str, out_val, TRUE);
}

static gboolean parse_int64_exact(const char *str, gint64 *out_val)
{
	return parse_int64_impl(str, out_val, TRUE);
}

static gboolean parse_double_exact(const char *str, double *out_val)
{
	return parse_double_impl(str, out_val, TRUE);
}

static void record_metadata_field(GString *dst, PNGMDData *fields, const char *label, const char *value)
{
	if (!label || !value || value[0] == '\0') return;
	if (fields != NULL) {
		png_metadata_add_len(fields, label, value, strlen(value));
	} else if (dst != NULL) {
		g_string_append_printf(dst, "%s: %s\n", label, value);
	}
}

static void append_formatted_double(GString *dst, PNGMDData *fields, const char *label, const char *fmt, double value)
{
	char num_buf[G_ASCII_DTOSTR_BUF_SIZE];
	g_ascii_formatd(num_buf, sizeof(num_buf), fmt, value);
	record_metadata_field(dst, fields, label, num_buf);
}

static gboolean set_dropdown_from_const_list(GtkWidget *dd, const char *const *list, const char *value)
{
	if (!dd || !list || !value) return FALSE;
	int idx = check_list_contains_item(list, value);
	if (idx >= 0 && list[idx] != NULL && strcmp(list[idx], value) == 0) {
		gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), (guint)idx);
		return TRUE;
	}
	return FALSE;
}

static gboolean set_dropdown_from_gtk_list(GtkWidget *dd, const char *value)
{
	if (!dd || !value) return FALSE;
	GListModel *model = gtk_drop_down_get_model(GTK_DROP_DOWN(dd));
	if (GTK_IS_STRING_LIST(model)) {
		int idx = check_gtk_list_contains_item(GTK_STRING_LIST(model), value);
		if (idx >= 0) {
			gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), (guint)idx);
			return TRUE;
		} else {
			gtk_drop_down_set_selected(GTK_DROP_DOWN(dd), 0);
		}
	}
	return FALSE;
}

static void set_clipboard_text_safe(GtkWidget *win, const char *text)
{
	if (!win || !text) return;
	GdkClipboard *clipboard = gtk_widget_get_clipboard(win);
	if (clipboard != NULL) {
		gdk_clipboard_set_text(clipboard, text);
	}
}

static void png_metadata_append_chunk(PNGMDData *meta, const gchar *keyword, const gchar *content, gsize content_len)
{
	if (!meta || !meta->md_entries) return;

	const gchar *safe_key = keyword ? keyword : "";
	const gchar *safe_val = content ? content : "";

	if (content_len > (gsize)G_MAXSSIZE) {
		content_len = (gsize)G_MAXSSIZE;
	}

	PNGTextEntry *entry = g_new(PNGTextEntry, 1);
	if (g_utf8_validate(safe_key, -1, NULL)) {
		entry->keyword = g_strdup(safe_key);
	} else {
		entry->keyword = g_utf8_make_valid(safe_key, -1);
	}

	if (g_utf8_validate(safe_val, (gssize)content_len, NULL)) {
		entry->content = g_string_new_len(safe_val, (gssize)content_len);
	} else {
		gchar *valid = g_utf8_make_valid(safe_val, (gssize)content_len);
		entry->content = g_string_new(valid);
		g_free(valid);
	}

	g_ptr_array_add(meta->md_entries, entry);
}

static gboolean has_np_metadata(const PNGMDData *meta)
{
	if (!meta || !meta->md_entries) return FALSE;

	for (guint i = 0; i < meta->md_entries->len; i++) {
		const PNGTextEntry *entry = g_ptr_array_index(meta->md_entries, i);
		if (entry && entry->keyword && g_str_has_prefix(entry->keyword, "NP-")) {
			return TRUE;
		}
	}

	return FALSE;
}

static const char *png_metadata_get(const PNGMDData *meta, const gchar *keyword)
{
	if (!meta || !meta->md_entries || !keyword) return NULL;

	for (guint i = 0; i < meta->md_entries->len; i++) {
		const PNGTextEntry *entry = g_ptr_array_index(meta->md_entries, i);
		if (entry && entry->content && g_strcmp0(entry->keyword, keyword) == 0) {
			return entry->content->str;
		}
	}

	return NULL;
}

static GString *png_metadata_to_legacy_string(const PNGMDData *meta)
{
	GString *raw = g_string_new(NULL);
	if (!meta || !meta->md_entries) return raw;

	for (guint i = 0; i < meta->md_entries->len; i++) {
		const PNGTextEntry *entry = g_ptr_array_index(meta->md_entries, i);
		if (!entry) continue;
		const char *key = entry->keyword ? entry->keyword : "";
		const char *val = (entry->content && entry->content->str) ? entry->content->str : "";
		g_string_append_printf(raw, "%s %s\n", key, val);
	}

	return raw;
}

static PNGMDData *read_png_text_chunks(const char *path, const char **err_msg)
{
	if (!path || path[0] == '\0') {
		if (err_msg) *err_msg = "Invalid file path";
		return NULL;
	}

	FILE *fp = g_fopen(path, "rb");
	if (!fp) {
		fprintf(stderr, "File opening failed.\n");
		if (err_msg) *err_msg = "File opening failed";
		return NULL;
	}

	png_structp png = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, NULL, NULL);
	if (!png) {
		fprintf(stderr, "png_create_read_struct failed.\n");
		fclose(fp);
		if (err_msg) *err_msg = "png_create_read_struct failed";
		return NULL;
	}

	png_infop info = png_create_info_struct(png);
	if (!info) {
		fprintf(stderr, "png_create_info_struct failed.\n");
		png_destroy_read_struct(&png, NULL, NULL);
		fclose(fp);
		if (err_msg) *err_msg = "png_create_info_struct failed";
		return NULL;
	}

	if (setjmp(png_jmpbuf(png))) {
		fprintf(stderr, "Error during PNG initialization.\n");
		png_destroy_read_struct(&png, &info, NULL);
		fclose(fp);
		if (err_msg) *err_msg = "Error during PNG initialization";
		return NULL;
	}

	png_init_io(png, fp);
	png_read_info(png, info);

	png_textp text = NULL;
	int num_text = 0;
	png_get_text(png, info, &text, &num_text);

	PNGMDData *md = png_metadata_new();
	if (text != NULL && num_text > 0) {
		for (int i = 0; i < num_text; i++) {
			const char *key = text[i].key ? text[i].key : "";
			const char *val = text[i].text ? text[i].text : "";
			gsize val_len = 0;
			if (text[i].text != NULL) {
				if (text[i].compression == PNG_ITXT_COMPRESSION_NONE ||
				    text[i].compression == PNG_ITXT_COMPRESSION_zTXt) {
					val_len = text[i].itxt_length;
				} else {
					val_len = text[i].text_length;
				}
				if (val_len == 0 && val[0] != '\0') {
					val_len = strlen(val);
				}
			}
			png_metadata_append_chunk(md, key, val, val_len);
		}
	}

	png_destroy_read_struct(&png, &info, NULL);
	fclose(fp);

	return md;
}

static void apply_np_gtk_dd(const PNGMDData *md, const char *key, const char *copy_label,
	GtkWidget *dd, gboolean skip_none_in_copy, gboolean set_widgets, gboolean copy_all,
	GString *l2, PNGMDData *fields, int *n_loaded)
{
	const char *val = png_metadata_get(md, key);
	if (!val || val[0] == '\0') return;

	if (set_widgets) {
		if (set_dropdown_from_gtk_list(dd, val)) {
			(*n_loaded)++;
		} else if (dd != NULL) {
			fprintf(stderr, "Failed to find '%s' for %s.\n", val, key);
		}
	} else if (copy_all) {
		if (!skip_none_in_copy || g_strcmp0(val, OPTIONAL_ITEMS) != 0) {
			record_metadata_field(l2, fields, copy_label, val);
		}
	}
}

static void apply_np_const_dd(const PNGMDData *md, const char *key, const char *copy_label,
	GtkWidget *dd, const char *const *list, gboolean skip_disabled_in_copy,
	gboolean set_widgets, gboolean copy_all, GString *l2, PNGMDData *fields, int *n_loaded)
{
	const char *val = png_metadata_get(md, key);
	if (!val || val[0] == '\0') return;

	if (set_widgets) {
		if (set_dropdown_from_const_list(dd, list, val)) {
			(*n_loaded)++;
		} else if (dd != NULL) {
			fprintf(stderr, "Failed to parse %s value '%s'.\n", key, val);
		}
	} else if (copy_all) {
		if (!skip_disabled_in_copy || g_strcmp0(val, "Disabled") != 0) {
			record_metadata_field(l2, fields, copy_label, val);
		}
	}
}

static void apply_np_int_spin(const PNGMDData *md, const char *key, const char *copy_label,
	GtkWidget *spin, gboolean include_in_copy, gboolean set_widgets, gboolean copy_all,
	GString *l2, PNGMDData *fields, int *n_loaded)
{
	const char *val = png_metadata_get(md, key);
	if (!val || val[0] == '\0') return;

	int int_val = 0;
	if (!parse_int_exact(val, &int_val) || int_val < 0) {
		fprintf(stderr, "Failed to parse %s data.\n", key);
		return;
	}

	if (set_widgets && spin) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), int_val);
		(*n_loaded)++;
	} else if (copy_all && include_in_copy) {
		char num_buf[32];
		g_snprintf(num_buf, sizeof(num_buf), "%d", int_val);
		record_metadata_field(l2, fields, copy_label, num_buf);
	}
}

static void apply_np_double_spin(const PNGMDData *md, const char *key, const char *copy_label,
	const char *fmt, GtkWidget *spin, gboolean include_in_copy, gboolean skip_nonpositive_in_copy,
	gboolean set_widgets, gboolean copy_all, GString *l2, PNGMDData *fields, int *n_loaded)
{
	const char *val = png_metadata_get(md, key);
	if (!val || val[0] == '\0') return;

	double dbl_val = 0.0;
	if (!parse_double_exact(val, &dbl_val) || dbl_val < 0.0) {
		fprintf(stderr, "Failed to parse %s data.\n", key);
		return;
	}

	if (set_widgets && spin) {
		gtk_spin_button_set_value(GTK_SPIN_BUTTON(spin), dbl_val);
		(*n_loaded)++;
	} else if (copy_all && include_in_copy && (!skip_nonpositive_in_copy || dbl_val > 0.0)) {
		append_formatted_double(l2, fields, copy_label, fmt, dbl_val);
	}
}

static void apply_np_metadata(const PNGMDData *md, MetadataTask copy_info, LoadPNGData *data, GString *l2, PNGMDData *fields, int *n_loaded, gboolean *copied_pp, gboolean *copied_np)
{
	gboolean set_widgets = (copy_info == METADATA_TASK_LOAD_WIDGETS);
	gboolean extract_fields = (copy_info == METADATA_TASK_EXTRACT_FIELDS);
	gboolean copy_all = (copy_info == METADATA_TASK_COPY_ALL);
	gboolean collect_all = (copy_all || extract_fields);
	gboolean copy_pp = (copy_info == METADATA_TASK_COPY_POSITIVE || copy_all);
	gboolean copy_np = (copy_info == METADATA_TASK_COPY_NEGATIVE || copy_all);

	const char *pos_prompt = png_metadata_get(md, "NP-Pos-Prompt");
	const char *neg_prompt = png_metadata_get(md, "NP-Neg-Prompt");

	if (set_widgets && (pos_prompt != NULL || neg_prompt != NULL)) {
		if (data->box_model_adapters_cards) {
			clear_adapter_cards(data->box_model_adapters_cards);
		}
		if (data->lora_dd) {
			gtk_drop_down_set_selected(GTK_DROP_DOWN(data->lora_dd), 0);
		}
		if (data->embedding_dd) {
			gtk_drop_down_set_selected(GTK_DROP_DOWN(data->embedding_dd), 0);
		}
	}

	if ((set_widgets || copy_pp || extract_fields) && pos_prompt != NULL) {
		if (set_widgets && data->pos_tb) {
			GtkBox *adapters_box = data->box_model_adapters_cards ? GTK_BOX(data->box_model_adapters_cards) : NULL;
			char *p2 = extract_adapters_from_prompt(adapters_box,
				data->lora_dd, ADAPTER_LORA, POSITIVE_EMBEDDING, pos_prompt);
			char *pprompt = extract_adapters_from_prompt(adapters_box,
				data->embedding_dd, ADAPTER_EMBEDDING, POSITIVE_EMBEDDING, p2 ? p2 : pos_prompt);
			gtk_text_buffer_set_text(data->pos_tb, pprompt ? pprompt : "", -1);
			(*n_loaded)++;
			g_free(p2);
			g_free(pprompt);
		} else if (extract_fields) {
			record_metadata_field(NULL, fields, "Positive Prompt", pos_prompt);
		} else if (copy_all) {
			if (pos_prompt[0] != '\0') {
				g_string_append_printf(l2, "Prompt: %s\n", pos_prompt);
			}
		} else if (copy_pp && pos_prompt[0] != '\0') {
			set_clipboard_text_safe(data->win, pos_prompt);
			*copied_pp = TRUE;
		}
	}

	if ((set_widgets || copy_np || extract_fields) && neg_prompt != NULL) {
		if (set_widgets && data->neg_tb) {
			GtkBox *adapters_box = data->box_model_adapters_cards ? GTK_BOX(data->box_model_adapters_cards) : NULL;
			char *nprompt = extract_adapters_from_prompt(adapters_box,
				data->embedding_dd, ADAPTER_EMBEDDING, NEGATIVE_EMBEDDING, neg_prompt);
			gtk_text_buffer_set_text(data->neg_tb, nprompt ? nprompt : "", -1);
			(*n_loaded)++;
			g_free(nprompt);
		} else if (extract_fields) {
			record_metadata_field(NULL, fields, "Negative Prompt", neg_prompt);
		} else if (copy_all) {
			if (neg_prompt[0] != '\0') {
				g_string_append_printf(l2, "Negative Prompt: %s\n", neg_prompt);
			}
		} else if (copy_np && neg_prompt[0] != '\0') {
			set_clipboard_text_safe(data->win, neg_prompt);
			*copied_np = TRUE;
		}
	}

	if (!set_widgets && !collect_all) return;

	const char *cnet_val = png_metadata_get(md, "NP-CNet");
	const char *hires_upscaler_val = png_metadata_get(md, "NP-Hires-Upscaler");
	gboolean has_cnet = (cnet_val != NULL && cnet_val[0] != '\0' && g_strcmp0(cnet_val, OPTIONAL_ITEMS) != 0);
	gboolean has_hires = (hires_upscaler_val != NULL && hires_upscaler_val[0] != '\0' && g_strcmp0(hires_upscaler_val, "Disabled") != 0);

	apply_np_gtk_dd(md, "NP-Checkpoint", "Checkpoint", data->checkpoint_dd, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_const_dd(md, "NP-Model-Family", "Model Family", data->checkpoint_family_dd, LIST_MODEL_FAMILIES, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-VAE", "VAE", data->vae_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-CNet", "ControlNet", data->cnet_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-Upscaler", "Upscaler", data->upscaler_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-Clip-l", "Clip_l", data->clip_l_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-Clip-g", "Clip_g", data->clip_g_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-Text-Enc", "Text Encoder", data->text_enc_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-LLM-Vision", "LLM Vision", data->llm_vision_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_gtk_dd(md, "NP-Tokenizer", "Tokenizer", data->tokenizer_dd, TRUE, set_widgets, collect_all, l2, fields, n_loaded);

	apply_np_int_spin(md, "NP-Steps", "Steps", data->steps_spin, TRUE, set_widgets, collect_all, l2, fields, n_loaded);

	// Disable the batch count loading, I think it’s better this way.
	//apply_np_int_spin(md, "NP-Batch-Count", "Batch count", data->batch_count_spin, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	
	apply_np_double_spin(md, "NP-CFG-Scale", "CFG scale", "%.1f", data->cfg_spin, TRUE, FALSE, set_widgets, collect_all, l2, fields, n_loaded);

	const char *seed_val_str = png_metadata_get(md, "NP-Seed");
	if (seed_val_str != NULL && seed_val_str[0] != '\0') {
		gint64 seed_val = -1;
		if (parse_int64_exact(seed_val_str, &seed_val) && seed_val >= -1) {
			if (set_widgets && data->seed_entry) {
				char seed_str[32];
				g_snprintf(seed_str, sizeof(seed_str), "%" G_GINT64_FORMAT, seed_val);
				gtk_editable_set_text(GTK_EDITABLE(data->seed_entry), seed_str);
				(*n_loaded)++;
			} else if (collect_all) {
				char seed_str[32];
				g_snprintf(seed_str, sizeof(seed_str), "%" G_GINT64_FORMAT, seed_val);
				record_metadata_field(l2, fields, "Seed", seed_str);
			}
		} else {
			fprintf(stderr, "Failed to parse NP-Seed data.\n");
		}
	}

	const char *width_val = png_metadata_get(md, "NP-Width");
	const char *height_val = png_metadata_get(md, "NP-Height");
	if (set_widgets) {
		if (width_val != NULL && width_val[0] != '\0') {
			if (set_dropdown_from_const_list(data->width_dd, LIST_RESOLUTIONS_STR, width_val)) {
				(*n_loaded)++;
			} else if (data->width_dd != NULL) {
				fprintf(stderr, "Failed to parse NP-Width value '%s'.\n", width_val);
			}
		}
		if (height_val != NULL && height_val[0] != '\0') {
			if (set_dropdown_from_const_list(data->height_dd, LIST_RESOLUTIONS_STR, height_val)) {
				(*n_loaded)++;
			} else if (data->height_dd != NULL) {
				fprintf(stderr, "Failed to parse NP-Height value '%s'.\n", height_val);
			}
		}
	} else if (collect_all) {
		gboolean has_w = (width_val != NULL && width_val[0] != '\0');
		gboolean has_h = (height_val != NULL && height_val[0] != '\0');
		if (fields != NULL) {
			if (has_w) record_metadata_field(NULL, fields, "Width", width_val);
			if (has_h) record_metadata_field(NULL, fields, "Height", height_val);
		} else if (has_w && has_h) {
			g_string_append_printf(l2, "Width: %s, Height: %s\n", width_val, height_val);
		} else if (has_w) {
			g_string_append_printf(l2, "Width: %s\n", width_val);
		} else if (has_h) {
			g_string_append_printf(l2, "Height: %s\n", height_val);
		}
	}

	apply_np_const_dd(md, "NP-Sampler", "Sampler", data->sampler_dd, LIST_SAMPLES, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_const_dd(md, "NP-Scheduler", "Scheduler", data->scheduler_dd, LIST_SCHEDULES, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_int_spin(md, "NP-Clip-Skip", "Clip skip", data->clip_skip_spin, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_double_spin(md, "NP-Denoise-Str", "Denoising strength", "%.2f", data->denoise_spin, TRUE, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_double_spin(md, "NP-CNet-Str", "ControlNet Str", "%.2f", data->cnet_strength_spin, has_cnet, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_double_spin(md, "NP-Flow-Shift", "Flow Shift", "%.1f", data->flow_shift_spin, TRUE, TRUE, set_widgets, collect_all, l2, fields, n_loaded);

	apply_np_const_dd(md, "NP-Hires-Upscaler", "Hires upscaler", data->hires_upscaler_dd, LIST_HIRES_UPSCALERS, TRUE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_double_spin(md, "NP-Hires-Scale", "Hires scale", "%.2f", data->hires_scale_spin, has_hires, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_int_spin(md, "NP-Hires-Steps", "Hires steps", data->hires_steps_spin, has_hires, set_widgets, collect_all, l2, fields, n_loaded);
	apply_np_double_spin(md, "NP-Hires-Denoise", "Hires Denoising strength", "%.2f", data->hires_denoise_spin, has_hires, FALSE, set_widgets, collect_all, l2, fields, n_loaded);
}

static void apply_legacy_metadata(const GString *l1, MetadataTask copy_info, LoadPNGData *data,
	GString *l2, PNGMDData *fields, int *n_loaded, gboolean *copied_pp, gboolean *copied_np)
{
	gboolean set_widgets = (copy_info == METADATA_TASK_LOAD_WIDGETS);
	gboolean extract_fields = (copy_info == METADATA_TASK_EXTRACT_FIELDS);
	gboolean copy_all = (copy_info == METADATA_TASK_COPY_ALL);
	gboolean collect_all = (copy_all || extract_fields);
	gboolean copy_pp = (copy_info == METADATA_TASK_COPY_POSITIVE || copy_all);
	gboolean copy_np = (copy_info == METADATA_TASK_COPY_NEGATIVE || copy_all);

	int n_err = 0;
	const char *ptr = NULL;

	gboolean is_new_format = (
		strstr(l1->str, "\"schema\":\"sdcpp.generation/") != NULL ||
		strstr(l1->str, "Schedule type: ") != NULL ||
		strstr(l1->str, "SDCPP Schedule: ") != NULL ||
		strstr(l1->str, "SDCPP Sampler: ") != NULL
	);

	if (set_widgets || copy_pp || extract_fields) {
		const char *params_colon = strstr(l1->str, "parameters:");
		const char *params_space = strstr(l1->str, "parameters ");
		if (params_colon && params_space) ptr = (params_colon < params_space) ? params_colon : params_space;
		else ptr = params_colon ? params_colon : params_space;

		if (ptr) {
			const char *start = ptr + strlen("parameters:");
			while (*start == ' ') start++;
			const char *neg_end = strstr(start, "\nNegative prompt:");
			const char *steps_end = strstr(start, "\nSteps:");
			const char *end = NULL;
			if (neg_end && steps_end) end = (neg_end < steps_end) ? neg_end : steps_end;
			else end = neg_end ? neg_end : steps_end;

			if (end && start < end) {
				char *p1 = g_strndup(start, (gsize)(end - start));

				if (set_widgets && data->pos_tb) {
					GtkBox *adapters_box = data->box_model_adapters_cards ? GTK_BOX(data->box_model_adapters_cards) : NULL;
					if (data->box_model_adapters_cards) {
						clear_adapter_cards(data->box_model_adapters_cards);
					}
					if (data->lora_dd) {
						gtk_drop_down_set_selected(GTK_DROP_DOWN(data->lora_dd), 0);
					}
					if (data->embedding_dd) {
						gtk_drop_down_set_selected(GTK_DROP_DOWN(data->embedding_dd), 0);
					}

					char *p2 = extract_adapters_from_prompt(adapters_box,
						data->lora_dd, ADAPTER_LORA, POSITIVE_EMBEDDING, p1);
					char *pprompt = extract_adapters_from_prompt(adapters_box,
						data->embedding_dd, ADAPTER_EMBEDDING, POSITIVE_EMBEDDING, p2 ? p2 : p1);
					gtk_text_buffer_set_text(data->pos_tb, pprompt ? pprompt : "", -1);

					(*n_loaded)++;
					g_free(p2);
					g_free(pprompt);
				} else if (extract_fields) {
					record_metadata_field(NULL, fields, "Positive Prompt", p1);
				} else if (copy_all) {
					g_string_append_printf(l2, "Prompt: %s\n", p1);
				} else if (copy_pp) {
					set_clipboard_text_safe(data->win, p1);
					*copied_pp = TRUE;
				}
				g_free(p1);
			} else {
				fprintf(stderr, "Failed to parse positive prompt data.\n");
				n_err++;
			}
		} else {
			fprintf(stderr, "Failed to parse positive prompt data.\n");
			n_err++;
		}
	}

	if (set_widgets || copy_np || extract_fields) {
		ptr = strstr(l1->str, "Negative prompt:");
		if (ptr) {
			const char *start = ptr + strlen("Negative prompt:");
			while (*start == ' ') start++;
			const char *end = strstr(start, "\nSteps:");
			if (end && start <= end) {
				char *p1 = g_strndup(start, (gsize)(end - start));

				if (set_widgets && data->neg_tb) {
					GtkBox *adapters_box = data->box_model_adapters_cards ? GTK_BOX(data->box_model_adapters_cards) : NULL;
					char *nprompt = extract_adapters_from_prompt(adapters_box,
						data->embedding_dd, ADAPTER_EMBEDDING, NEGATIVE_EMBEDDING, p1);
					gtk_text_buffer_set_text(data->neg_tb, nprompt ? nprompt : "", -1);

					(*n_loaded)++;
					g_free(nprompt);
				} else if (extract_fields) {
					record_metadata_field(NULL, fields, "Negative Prompt", p1);
				} else if (copy_all) {
					if (p1[0] != '\0') {
						g_string_append_printf(l2, "Negative Prompt: %s\n", p1);
					}
				} else if (copy_np && p1[0] != '\0') {
					set_clipboard_text_safe(data->win, p1);
					*copied_np = TRUE;
				}
				g_free(p1);
			} else {
				fprintf(stderr, "Failed to parse negative prompt data.\n");
				n_err++;
			}
		} else {
			if (n_err > 0) {
				fprintf(stderr, "Failed to parse negative prompt data.\n");
				n_err++;
			} else if (set_widgets && data->neg_tb) {
				gtk_text_buffer_set_text(data->neg_tb, "", -1);
			}
		}
	}

	if (set_widgets || collect_all) {
		ptr = strstr(l1->str, "Steps: ");
		if (ptr) {
			int steps_int = 0;
			if (parse_int_value(ptr + strlen("Steps: "), &steps_int)) {
				if (set_widgets && data->steps_spin) {
					gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->steps_spin), steps_int);
					(*n_loaded)++;
				} else if (collect_all) {
					char num_buf[32];
					g_snprintf(num_buf, sizeof(num_buf), "%d", steps_int);
					record_metadata_field(l2, fields, "Steps", num_buf);
				}
			} else {
				fprintf(stderr, "Failed to parse steps data.\n");
				n_err++;
			}
		} else {
			fprintf(stderr, "Failed to parse steps data.\n");
			n_err++;
		}

		ptr = strstr(l1->str, "CFG scale: ");
		if (ptr) {
			double cfg_double = 0.0;
			if (parse_double_value(ptr + strlen("CFG scale: "), &cfg_double)) {
				if (set_widgets && data->cfg_spin) {
					gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->cfg_spin), cfg_double);
					(*n_loaded)++;
				} else if (collect_all) {
					append_formatted_double(l2, fields, "CFG scale", "%.1f", cfg_double);
				}
			} else {
				fprintf(stderr, "Failed to parse CFG data.\n");
				n_err++;
			}
		} else {
			fprintf(stderr, "Failed to parse CFG data.\n");
			n_err++;
		}

		ptr = strstr(l1->str, "Seed: ");
		if (ptr) {
			gint64 seed_val = -1;
			if (parse_int64_value(ptr + strlen("Seed: "), &seed_val) && seed_val >= -1) {
				if (set_widgets && data->seed_entry) {
					char seed_str[32];
					g_snprintf(seed_str, sizeof(seed_str), "%" G_GINT64_FORMAT, seed_val);
					gtk_editable_set_text(GTK_EDITABLE(data->seed_entry), seed_str);
					(*n_loaded)++;
				} else if (collect_all) {
					char seed_str[32];
					g_snprintf(seed_str, sizeof(seed_str), "%" G_GINT64_FORMAT, seed_val);
					record_metadata_field(l2, fields, "Seed", seed_str);
				}
			} else {
				fprintf(stderr, "Failed to parse seed data.\n");
				n_err++;
			}
		} else {
			fprintf(stderr, "Failed to parse seed data.\n");
			n_err++;
		}

		ptr = strstr(l1->str, "Size: ");
		if (ptr) {
			const char *start = ptr + strlen("Size: ");
			char *end_w = NULL;
			char *end_h = NULL;
			errno = 0;
			gint64 w_val = g_ascii_strtoll(start, &end_w, 10);
			gboolean size_ok = FALSE;
			int width_int = 0;
			int height_int = 0;

			if (end_w != start && errno != ERANGE && w_val > 0 && w_val <= INT_MAX && (*end_w == 'x' || *end_w == 'X')) {
				errno = 0;
				gint64 h_val = g_ascii_strtoll(end_w + 1, &end_h, 10);
				if (end_h != end_w + 1 && errno != ERANGE && h_val > 0 && h_val <= INT_MAX) {
					width_int = (int)w_val;
					height_int = (int)h_val;
					size_ok = TRUE;
				}
			}

			if (size_ok) {
				if (set_widgets) {
					char width_str[32];
					char height_str[32];
					g_snprintf(width_str, sizeof(width_str), "%d", width_int);
					g_snprintf(height_str, sizeof(height_str), "%d", height_int);

					set_dropdown_from_const_list(data->width_dd, LIST_RESOLUTIONS_STR, width_str);
					set_dropdown_from_const_list(data->height_dd, LIST_RESOLUTIONS_STR, height_str);
					(*n_loaded)++;
				} else if (collect_all) {
					if (fields != NULL) {
						char width_str[32];
						char height_str[32];
						g_snprintf(width_str, sizeof(width_str), "%d", width_int);
						g_snprintf(height_str, sizeof(height_str), "%d", height_int);
						record_metadata_field(NULL, fields, "Width", width_str);
						record_metadata_field(NULL, fields, "Height", height_str);
					} else {
						g_string_append_printf(l2, "Width: %d, Height: %d\n", width_int, height_int);
					}
				}
			} else {
				fprintf(stderr, "Failed to parse image size data.\n");
				n_err++;
			}
		} else {
			fprintf(stderr, "Failed to parse image size data.\n");
			n_err++;
		}

		char checkpoint_str[MAX_PROPERTY_LENGTH];
		if (extract_delimited_value(l1->str, "Model: ", ",\r\n", checkpoint_str, sizeof(checkpoint_str))) {
			if (set_widgets) {
				set_dropdown_from_gtk_list(data->checkpoint_dd, checkpoint_str);
				(*n_loaded)++;
			} else if (collect_all) {
				record_metadata_field(l2, fields, "Checkpoint", checkpoint_str);
			}
		} else {
			fprintf(stderr, "Failed to parse checkpoint data.\n");
			n_err++;
		}

		if (is_new_format) {
			char sampler_str[MAX_PROPERTY_LENGTH];
			gboolean sampler_found = extract_quoted_value(l1->str, "\"sample_method\":\"", sampler_str, sizeof(sampler_str));
			if (!sampler_found) {
				sampler_found = extract_delimited_value(l1->str, "Sampler: ", ",\r\n", sampler_str, sizeof(sampler_str));
			}

			if (sampler_found) {
				if (set_widgets) {
					set_dropdown_from_const_list(data->sampler_dd, LIST_SAMPLES, sampler_str);
					(*n_loaded)++;
				} else if (collect_all) {
					record_metadata_field(l2, fields, "Sampler", sampler_str);
				}
			} else {
				fprintf(stderr, "Failed to parse sampler data.\n");
				n_err++;
			}

			char scheduler_str[MAX_PROPERTY_LENGTH];
			gboolean scheduler_found = extract_quoted_value(l1->str, "\"scheduler\":\"", scheduler_str, sizeof(scheduler_str));
			if (!scheduler_found) {
				scheduler_found = extract_delimited_value(l1->str, "Schedule type: ", ",\r\n", scheduler_str, sizeof(scheduler_str));
			}
			if (!scheduler_found) {
				scheduler_found = extract_delimited_value(l1->str, "SDCPP Schedule: ", ",\r\n", scheduler_str, sizeof(scheduler_str));
			}

			if (scheduler_found) {
				if (set_widgets) {
					set_dropdown_from_const_list(data->scheduler_dd, LIST_SCHEDULES, scheduler_str);
					(*n_loaded)++;
				} else if (collect_all) {
					record_metadata_field(l2, fields, "Scheduler", scheduler_str);
				}
			} else {
				fprintf(stderr, "Failed to parse scheduler data.\n");
				n_err++;
			}
		} else {
			ptr = strstr(l1->str, "Sampler: ");
			gboolean old_sampler_ok = FALSE;
			char sampler_str[MAX_PROPERTY_LENGTH];
			char scheduler_str[MAX_PROPERTY_LENGTH];

			if (ptr) {
				const char *start = ptr + strlen("Sampler: ");
				while (*start == ' ') start++;
				size_t line_len = strcspn(start, ",\r\n");
				const char *space = memchr(start, ' ', line_len);
				if (space != NULL && space > start) {
					size_t sampler_len = (size_t)(space - start);
					const char *sched_start = space + 1;
					while (sched_start < start + line_len && *sched_start == ' ') sched_start++;
					size_t sched_len = (size_t)((start + line_len) - sched_start);
					if (sched_len > 0) {
						copy_utf8_bounded(start, sampler_len, sampler_str, sizeof(sampler_str));
						copy_utf8_bounded(sched_start, sched_len, scheduler_str, sizeof(scheduler_str));
						old_sampler_ok = TRUE;
					}
				}
			}

			if (old_sampler_ok) {
				if (set_widgets) {
					set_dropdown_from_const_list(data->sampler_dd, LIST_SAMPLES, sampler_str);
					set_dropdown_from_const_list(data->scheduler_dd, LIST_SCHEDULES, scheduler_str);
					(*n_loaded)++;
				} else if (collect_all) {
					if (fields != NULL) {
						record_metadata_field(NULL, fields, "Sampler", sampler_str);
						record_metadata_field(NULL, fields, "Scheduler", scheduler_str);
					} else {
						g_string_append_printf(l2, "Sampler: %s, Scheduler: %s\n", sampler_str, scheduler_str);
					}
				}
			} else {
				fprintf(stderr, "Failed to parse sampler data.\n");
				n_err++;
			}
		}

		ptr = strstr(l1->str, ", VAE: ");
		if (ptr) {
			char vae_str[MAX_PROPERTY_LENGTH];
			if (extract_delimited_value(ptr, ", VAE: ", ",\r\n", vae_str, sizeof(vae_str))) {
				if (set_widgets) {
					set_dropdown_from_gtk_list(data->vae_dd, vae_str);
					(*n_loaded)++;
				} else if (collect_all) {
					record_metadata_field(l2, fields, "VAE", vae_str);
				}
			} else {
				fprintf(stderr, "Failed to parse VAE data.\n");
				if (n_err == 0 && set_widgets && data->vae_dd) {
					gtk_drop_down_set_selected(GTK_DROP_DOWN(data->vae_dd), 0);
				}
				n_err++;
			}
		} else {
			if (n_err > 0) {
				fprintf(stderr, "Failed to parse VAE data.\n");
				n_err++;
			} else if (set_widgets && data->vae_dd) {
				gtk_drop_down_set_selected(GTK_DROP_DOWN(data->vae_dd), 0);
			}
		}

		ptr = strstr(l1->str, ", Clip skip: ");
		if (ptr) {
			int clip_skip_value = 0;
			if (parse_int_value(ptr + strlen(", Clip skip: "), &clip_skip_value)) {
				if (set_widgets && data->clip_skip_spin) {
					gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->clip_skip_spin), clip_skip_value);
					(*n_loaded)++;
				} else if (collect_all) {
					char num_buf[32];
					g_snprintf(num_buf, sizeof(num_buf), "%d", clip_skip_value);
					record_metadata_field(l2, fields, "Clip skip", num_buf);
				}
			} else {
				fprintf(stderr, "Failed to parse Clip skip data.\n");
				n_err++;
			}
		} else {
			fprintf(stderr, "Failed to parse Clip skip data.\n");
			n_err++;
		}

		const char *upscaler_key = ", Hires upscaler: ";
		ptr = strstr(l1->str, upscaler_key);
		if (!ptr) {
			upscaler_key = ", Hires upscale: ";
			ptr = strstr(l1->str, upscaler_key);
		}
		if (ptr) {
			char hires_upscaler_str[MAX_PROPERTY_LENGTH];
			if (extract_delimited_value(ptr, upscaler_key, ",\r\n", hires_upscaler_str, sizeof(hires_upscaler_str))) {
				if (set_widgets) {
					set_dropdown_from_gtk_list(data->hires_upscaler_dd, hires_upscaler_str);
					(*n_loaded)++;
				} else if (collect_all) {
					if (fields != NULL) {
						record_metadata_field(NULL, fields, "Hires upscaler", hires_upscaler_str);
					} else {
						g_string_append_printf(l2, "Hires upscale: %s\n", hires_upscaler_str);
					}
				}
			} else {
				fprintf(stderr, "Failed to parse Hires upscale data.\n");
				if (n_err == 0 && set_widgets && data->hires_upscaler_dd) {
					gtk_drop_down_set_selected(GTK_DROP_DOWN(data->hires_upscaler_dd), 0);
				}
				n_err++;
			}
		} else {
			if (n_err > 0) {
				fprintf(stderr, "Failed to parse Hires upscale data.\n");
				n_err++;
			} else if (set_widgets && data->hires_upscaler_dd) {
				gtk_drop_down_set_selected(GTK_DROP_DOWN(data->hires_upscaler_dd), 0);
			}
		}

		const char *scale_str = NULL;
		if ((ptr = strstr(l1->str, ", Hires scale: ")) != NULL) {
			scale_str = ptr + strlen(", Hires scale: ");
		} else {
			const char *slg_open = strstr(l1->str, "\"slg\":{");
			const char *slg_close = slg_open ? strchr(slg_open, '}') : NULL;

			ptr = strstr(l1->str, ",\"scale\":");
			while (ptr && slg_open && slg_close && ptr > slg_open && ptr < slg_close) {
				ptr = strstr(ptr + 1, ",\"scale\":");
			}
			if (ptr) scale_str = ptr + strlen(",\"scale\":");
		}

		if (scale_str) {
			double hires_scale_double = 0.0;
			if (parse_double_value(scale_str, &hires_scale_double)) {
				if (hires_scale_double >= 0.0) {
					if (set_widgets && data->hires_scale_spin) {
						gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->hires_scale_spin), hires_scale_double);
						(*n_loaded)++;
					} else if (collect_all) {
						append_formatted_double(l2, fields, "Hires scale", "%.2f", hires_scale_double);
					}
				}
			} else {
				fprintf(stderr, "Failed to parse Hires scale data.\n");
				n_err++;
			}
		} else if (n_err > 0) {
			fprintf(stderr, "Failed to parse Hires scale data.\n");
			n_err++;
		}

		ptr = strstr(l1->str, ", Hires steps: ");
		if (ptr) {
			int hires_steps_int = 0;
			if (parse_int_value(ptr + strlen(", Hires steps: "), &hires_steps_int)) {
				if (set_widgets && data->hires_steps_spin) {
					gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->hires_steps_spin), hires_steps_int);
					(*n_loaded)++;
				} else if (collect_all) {
					char num_buf[32];
					g_snprintf(num_buf, sizeof(num_buf), "%d", hires_steps_int);
					record_metadata_field(l2, fields, "Hires steps", num_buf);
				}
			} else {
				fprintf(stderr, "Failed to parse Hires steps data.\n");
				n_err++;
			}
		} else if (n_err > 0) {
			fprintf(stderr, "Failed to parse Hires steps data.\n");
			n_err++;
		}

		ptr = strstr(l1->str, ", Denoising strength: ");
		if (ptr) {
			double hires_denoising_str_double = 0.0;
			if (parse_double_value(ptr + strlen(", Denoising strength: "), &hires_denoising_str_double)) {
				if (set_widgets && data->hires_denoise_spin) {
					gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->hires_denoise_spin), hires_denoising_str_double);
					(*n_loaded)++;
				} else if (collect_all) {
					append_formatted_double(l2, fields, "Hires Denoising strength", "%.2f", hires_denoising_str_double);
				}
			} else {
				fprintf(stderr, "Failed to parse Hires denoising strength data.\n");
				n_err++;
			}
		} else if (n_err > 0) {
			fprintf(stderr, "Failed to parse Hires denoising strength data.\n");
			n_err++;
		}

		ptr = strstr(l1->str, ",\"strength\":");
		if (ptr) {
			double denoise_str_value = 0.0;
			if (parse_double_value(ptr + strlen(",\"strength\":"), &denoise_str_value)) {
				if (denoise_str_value >= 0.0 && denoise_str_value <= 1.0) {
					if (set_widgets && data->denoise_spin) {
						gtk_spin_button_set_value(GTK_SPIN_BUTTON(data->denoise_spin), denoise_str_value);
						(*n_loaded)++;
					} else if (collect_all) {
						append_formatted_double(l2, fields, "Denoising strength", "%.2f", denoise_str_value);
					}
				}
			} else {
				fprintf(stderr, "Failed to parse Denoise strength data.\n");
				n_err++;
			}
		} else if (!is_new_format) {
			fprintf(stderr, "Failed to parse Denoise strength data.\n");
			n_err++;
		}
	}
}

static PNGMDData *extract_png_metadata_fields(const gchar *path)
{
	if (!path || check_file_exists(path, 0) != 1) return NULL;

	PNGMDData *md = read_png_text_chunks(path, NULL);
	if (!md) return NULL;

	if (md->md_entries->len == 0) {
		png_metadata_free(md);
		return NULL;
	}

	PNGMDData *fields = png_metadata_new();
	LoadPNGData empty_data = {0};
	int n_loaded = 0;
	gboolean copied_pp = FALSE;
	gboolean copied_np = FALSE;

	if (has_np_metadata(md)) {
		apply_np_metadata(md, METADATA_TASK_EXTRACT_FIELDS, &empty_data, NULL, fields, &n_loaded, &copied_pp, &copied_np);
	} else {
		GString *l1 = png_metadata_to_legacy_string(md);
		apply_legacy_metadata(l1, METADATA_TASK_EXTRACT_FIELDS, &empty_data, NULL, fields, &n_loaded, &copied_pp, &copied_np);
		g_string_free(l1, TRUE);
	}

	png_metadata_free(md);

	if (fields->md_entries->len == 0) {
		png_metadata_free(fields);
		return NULL;
	}

	return fields;
}

void update_preview_metadata(PreviewImageData *data)
{
	if (!data || !data->metadata_list_box) return;

	GtkWidget *child = gtk_widget_get_first_child(data->metadata_list_box);
	while (child != NULL) {
		GtkWidget *next = gtk_widget_get_next_sibling(child);
		gtk_box_remove(GTK_BOX(data->metadata_list_box), child);
		child = next;
	}

	if (!data->image_files || !data->current_image_index ||
	data->image_files->len == 0 ||
	*data->current_image_index < 0 ||
	(guint)*data->current_image_index >= data->image_files->len) {
		GtkWidget *empty_label = gtk_label_new("No image in preview.");
		gtk_widget_set_halign(empty_label, GTK_ALIGN_CENTER);
		gtk_label_set_xalign(GTK_LABEL(empty_label), 0.5f);
		gtk_widget_set_margin_top(empty_label, MEDIUM_SPACING);
		gtk_widget_set_margin_bottom(empty_label, MEDIUM_SPACING);
		gtk_box_append(GTK_BOX(data->metadata_list_box), empty_label);
		return;
	}

	const gchar *img_path = g_ptr_array_index(data->image_files, (guint)*data->current_image_index);
	PNGMDData *fields = extract_png_metadata_fields(img_path);

	if (!fields || fields->md_entries->len == 0) {
		if (fields) png_metadata_free(fields);
		GtkWidget *empty_label = gtk_label_new("No metadata found for this image.");
		gtk_widget_set_halign(empty_label, GTK_ALIGN_CENTER);
		gtk_label_set_xalign(GTK_LABEL(empty_label), 0.5f);
		gtk_widget_set_margin_top(empty_label, MEDIUM_SPACING);
		gtk_widget_set_margin_bottom(empty_label, MEDIUM_SPACING);
		gtk_box_append(GTK_BOX(data->metadata_list_box), empty_label);
		return;
	}

	for (guint i = 0; i < fields->md_entries->len; i++) {
		const PNGTextEntry *entry = g_ptr_array_index(fields->md_entries, i);
		if (!entry || !entry->keyword || !entry->content || entry->content->len == 0) continue;

		GtkWidget *item_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, ZERO_SPACING);

		GtkWidget *label = gtk_label_new(entry->keyword);
		gtk_widget_set_halign(label, GTK_ALIGN_CENTER);
		gtk_label_set_xalign(GTK_LABEL(label), 0.5f);
		gtk_widget_add_css_class(label, "param_label");
		gtk_widget_set_margin_bottom(label, SMALL_SPACING);
		gtk_box_append(GTK_BOX(item_box), label);

		GtkWidget *tv = gtk_text_view_new();
		gtk_widget_add_css_class(tv, "custom_entry");
		gtk_widget_set_hexpand(tv, TRUE);
		gtk_widget_set_vexpand(tv, TRUE);
		gtk_text_view_set_wrap_mode(GTK_TEXT_VIEW(tv), GTK_WRAP_WORD_CHAR);
		gtk_text_view_set_editable(GTK_TEXT_VIEW(tv), FALSE);
		gtk_text_view_set_cursor_visible(GTK_TEXT_VIEW(tv), FALSE);
		gtk_text_view_set_top_margin(GTK_TEXT_VIEW(tv), SMALL_SPACING);
		gtk_text_view_set_bottom_margin(GTK_TEXT_VIEW(tv), SMALL_SPACING);
		gtk_text_view_set_left_margin(GTK_TEXT_VIEW(tv), MEDIUM_SPACING);
		gtk_text_view_set_right_margin(GTK_TEXT_VIEW(tv), MEDIUM_SPACING);
		gtk_widget_set_margin_end(tv, MEDIUM_SPACING);
		gtk_widget_set_margin_start(tv, MEDIUM_SPACING);
		gtk_widget_set_margin_bottom(tv, MEDIUM_SPACING);

		GtkTextBuffer *tb = gtk_text_view_get_buffer(GTK_TEXT_VIEW(tv));
		gint text_len = entry->content->len <= (gsize)G_MAXINT ? (gint)entry->content->len : G_MAXINT;
		gtk_text_buffer_set_text(tb, entry->content->str, text_len);

		if (g_strcmp0(entry->keyword, "Negative Prompt") == 0 || g_strcmp0(entry->keyword, "Positive Prompt") == 0) {
			GtkWidget *tv_scr = gtk_scrolled_window_new();
			gtk_widget_set_size_request(tv_scr, -1, 200);
			gtk_widget_set_margin_end(tv_scr, MEDIUM_SPACING);
			gtk_widget_set_margin_start(tv_scr, MEDIUM_SPACING);
			gtk_widget_set_margin_bottom(tv_scr, SMALL_SPACING);
			gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(tv_scr), tv);
			gtk_box_append(GTK_BOX(item_box), tv_scr);
		} else {
			gtk_widget_set_size_request(tv, -1, 26);
			gtk_box_append(GTK_BOX(item_box), tv);
		}

		gtk_box_append(GTK_BOX(data->metadata_list_box), item_box);
	}

	png_metadata_free(fields);
}

static void set_png_metadata(const gchar *path, MetadataTask copy_info, LoadPNGData *data)
{
	if (!path || !data) return;

	gboolean set_widgets = (copy_info == METADATA_TASK_LOAD_WIDGETS);
	gboolean copy_all = (copy_info == METADATA_TASK_COPY_ALL);
	gboolean copy_pp = (copy_info == METADATA_TASK_COPY_POSITIVE || copy_all);
	gboolean copy_np = (copy_info == METADATA_TASK_COPY_NEGATIVE || copy_all);

	const char *err_msg = NULL;
	PNGMDData *md = read_png_text_chunks(path, &err_msg);
	if (!md) {
		if (data->win) {
			show_simple_message(data->win, "Error loading PNG info", err_msg ? err_msg : "Failed to read PNG metadata", 1);
		}
		return;
	}

	GString *l2 = g_string_new(NULL);
	int n_loaded = 0;
	gboolean copied_pp = FALSE;
	gboolean copied_np = FALSE;

	if (has_np_metadata(md)) {
		apply_np_metadata(md, copy_info, data, l2, NULL, &n_loaded, &copied_pp, &copied_np);
	} else {
		GString *l1 = png_metadata_to_legacy_string(md);
		apply_legacy_metadata(l1, copy_info, data, l2, NULL, &n_loaded, &copied_pp, &copied_np);
		g_string_free(l1, TRUE);
	}

	if (copy_all) {
		if (l2->len > 0) {
			g_string_append_printf(l2, "Application: %s (stable-diffusion.cpp)", APP_NAME_VERSION);
			set_clipboard_text_safe(data->win, l2->str);
			if (data->main_overlay) show_toast_notification(GTK_OVERLAY(data->main_overlay), "Generation Info Copied!", FALSE, FALSE);
		} else if (data->main_overlay) {
			show_toast_notification(GTK_OVERLAY(data->main_overlay), "No generation info found.", FALSE, FALSE);
		}
	} else if (copy_pp) {
		if (data->main_overlay) {
			show_toast_notification(GTK_OVERLAY(data->main_overlay), copied_pp ? "Positive Prompt Copied!" : "No positive prompt found.", FALSE, FALSE);
		}
	} else if (copy_np) {
		if (data->main_overlay) {
			show_toast_notification(GTK_OVERLAY(data->main_overlay), copied_np ? "Negative Prompt Copied!" : "No negative prompt found.", FALSE, FALSE);
		}
	} else if (set_widgets) {
		if (data->main_overlay) {
			show_toast_notification(GTK_OVERLAY(data->main_overlay), n_loaded > 0 ? "Generation Info Loaded!" : "No generation info found.", FALSE, FALSE);
		}
	}

	png_metadata_free(md);
	g_string_free(l2, TRUE);
}

static gboolean set_img2img_texture_from_path(const char *path, GString *img2img_file_path,
	GtkWidget *image_wgt, GtkWidget *visibility_toggle_btn, GtkWidget *inpaint_check,
	GtkWidget *overlay_img2img, GtkWidget *main_overlay, GError **error)
{
	GdkTexture *texture = gdk_texture_new_from_filename(path, error);
	if (texture == NULL) return FALSE;

	if (inpaint_check) {
		gtk_check_button_set_active(GTK_CHECK_BUTTON(inpaint_check), FALSE);
	}
	if (overlay_img2img) {
		clear_img2img_overlay(GTK_OVERLAY(overlay_img2img));
	}
	if (img2img_file_path) {
		g_string_assign(img2img_file_path, path);
	}
	if (image_wgt) {
		gtk_picture_set_paintable(GTK_PICTURE(image_wgt), GDK_PAINTABLE(texture));
	}
	g_object_unref(texture);
	if (visibility_toggle_btn) {
		gtk_widget_add_css_class(visibility_toggle_btn, "custom_btn_img2img");
	}
	if (main_overlay) {
		show_toast_notification(GTK_OVERLAY(main_overlay), "Input image set.", FALSE, FALSE);
	}
	return TRUE;
}

static void apply_img2img_file(LoadImg2ImgData *data, const char *path)
{
	if (!data || !path) return;

	if (check_file_exists(path, 0) == 1) {
		GError *tex_err = NULL;
		if (set_img2img_texture_from_path(path, data->img2img_file_path, data->image_wgt,
		    data->img2img_visibility_toggle_btn, data->inpaint_check,
		    data->overlay_img2img, data->main_overlay, &tex_err)) {
			return;
		}
		g_printerr("Error loading image '%s': %s\n", path, tex_err ? tex_err->message : "Unknown error");
		g_clear_error(&tex_err);
	} else {
		g_printerr("Error loading image: The file '%s' is missing, corrupted, or invalid.\n", path);
	}

	if (data->win) {
		show_simple_message(data->win,
			"Error loading image",
			"Error loading image: The selected file is missing, corrupted, or invalid.\n", 1
		);
	}
}

#if GTK_CHECK_VERSION(4, 10, 0)
static void read_png_metadata(GObject *client, GAsyncResult *res, gpointer user_data)
{
	OpenPNGDialogContext *ctx = user_data;
	g_autoptr(GError) error = NULL;
	g_autoptr(GFile) png_file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(client), res, &error);

	if (!ctx) return;

	gboolean cancelled = g_cancellable_is_cancelled(ctx->cancellable);
	gboolean win_alive = (ctx->win != NULL);
	if (win_alive) {
		g_object_remove_weak_pointer(G_OBJECT(ctx->win), (gpointer *)&ctx->win);
	}

	if (!cancelled && win_alive && ctx->data != NULL) {
		LoadPNGData *data = ctx->data;

		if (error != NULL &&
		!g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED) &&
		!g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_CANCELLED) &&
		!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
			g_warning("Opening file for metadata failed: %s", error->message);
		}

		if (png_file != NULL) {
			gchar *img_path = g_file_get_path(png_file);
			if (img_path != NULL) {
				set_png_metadata(img_path, METADATA_TASK_LOAD_WIDGETS, data);
				g_free(img_path);
			}
		}

		if (data->cancellable == ctx->cancellable) {
			g_clear_object(&data->cancellable);
		}
	}

	g_object_unref(ctx->cancellable);
	g_free(ctx);
}

static void set_file_path(GObject *client, GAsyncResult *res, gpointer user_data)
{
	OpenImg2ImgDialogContext *ctx = user_data;
	g_autoptr(GError) error = NULL;
	g_autoptr(GFile) png_file = gtk_file_dialog_open_finish(GTK_FILE_DIALOG(client), res, &error);

	if (!ctx) return;

	gboolean cancelled = g_cancellable_is_cancelled(ctx->cancellable);
	gboolean win_alive = (ctx->win != NULL);
	if (win_alive) {
		g_object_remove_weak_pointer(G_OBJECT(ctx->win), (gpointer *)&ctx->win);
	}

	if (!cancelled && win_alive && ctx->data != NULL) {
		LoadImg2ImgData *data = ctx->data;

		if (error != NULL &&
		!g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_DISMISSED) &&
		!g_error_matches(error, GTK_DIALOG_ERROR, GTK_DIALOG_ERROR_CANCELLED) &&
		!g_error_matches(error, G_IO_ERROR, G_IO_ERROR_CANCELLED)) {
			g_warning("Opening file failed: %s", error->message);
		}

		if (png_file != NULL) {
			char *path = g_file_get_path(png_file);
			if (path != NULL) {
				apply_img2img_file(data, path);
				g_free(path);
			}
		}

		if (data->cancellable == ctx->cancellable) {
			g_clear_object(&data->cancellable);
		}
	}

	g_object_unref(ctx->cancellable);
	g_free(ctx);
}

#else
static void read_png_metadata_deprecated(GtkDialog *dialog, int response, gpointer user_data)
{
	if (response == GTK_RESPONSE_ACCEPT && user_data != NULL) {
		GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
		g_autoptr(GFile) png_file = gtk_file_chooser_get_file(chooser);

		if (png_file != NULL) {
			gchar *img_path = g_file_get_path(png_file);
			if (img_path != NULL) {
				set_png_metadata(img_path, METADATA_TASK_LOAD_WIDGETS, user_data);
				g_free(img_path);
			}
		}
	}
	gtk_window_destroy(GTK_WINDOW(dialog));
}

static void set_file_path_deprecated(GtkDialog *dialog, int response, gpointer user_data)
{
	if (response == GTK_RESPONSE_ACCEPT && user_data != NULL) {
		LoadImg2ImgData *data = user_data;
		GtkFileChooser *chooser = GTK_FILE_CHOOSER(dialog);
		g_autoptr(GFile) png_file = gtk_file_chooser_get_file(chooser);

		if (png_file != NULL) {
			char *path = g_file_get_path(png_file);
			if (path != NULL) {
				apply_img2img_file(data, path);
				g_free(path);
			}
		}
	}
	gtk_window_destroy(GTK_WINDOW(dialog));
}
#endif

static MetadataTask get_metadata_task_from_button(GtkWidget *btn, const char *func_name)
{
	const char *btn_label = gtk_button_get_label(GTK_BUTTON(btn));
	if (btn_label == NULL) return METADATA_TASK_LOAD_WIDGETS;
	if (g_strcmp0(btn_label, "Load Metadata") == 0) return METADATA_TASK_LOAD_WIDGETS;
	if (g_strcmp0(btn_label, "Copy Negative Prompt") == 0) return METADATA_TASK_COPY_NEGATIVE;
	if (g_strcmp0(btn_label, "Copy Positive Prompt") == 0) return METADATA_TASK_COPY_POSITIVE;
	if (g_strcmp0(btn_label, "Copy All") == 0) return METADATA_TASK_COPY_ALL;

	g_printerr("Error in function '%s': The label '%s' is not recognized.\n", func_name, btn_label);
	return METADATA_TASK_LOAD_WIDGETS;
}

void load_metadata_from_favorites(GtkWidget *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) {
		g_printerr("Critical error in function 'load_metadata_from_favorites'.\n");
		return;
	}

	GtkWidget *fav_image = GTK_WIDGET(user_data);
	FavoritesWindowData *favorites_d = g_object_get_data(G_OBJECT(btn), "favorites_d");

	if (favorites_d == NULL || favorites_d->load_png_info_d == NULL) {
		g_printerr("Critical error in function 'load_metadata_from_favorites'.\n");
		return;
	}

	g_autofree gchar *img_path = g_strdup(g_object_get_data(G_OBJECT(fav_image), "image-path"));
	if (img_path == NULL) {
		g_printerr("Failed to get image path.\n");
	} else if (check_file_exists(img_path, 0) == 1) {
		MetadataTask task = get_metadata_task_from_button(btn, "load_metadata_from_favorites");
		set_png_metadata(img_path, task, favorites_d->load_png_info_d);
	} else {
		g_printerr("File '%s' does not exist or cannot be accessed.\n", img_path);
	}

	GtkWidget *menu_btn_popover = gtk_widget_get_ancestor(btn, GTK_TYPE_POPOVER);
	if (menu_btn_popover && gtk_popover_get_autohide(GTK_POPOVER(menu_btn_popover))) {
		gtk_popover_popdown(GTK_POPOVER(menu_btn_popover));
	}
}

void load_from_img_preview(GtkWidget *btn, gpointer user_data)
{
	if (btn == NULL || user_data == NULL) return;

	LoadPNGData *data = user_data;
	if (data->image_files == NULL || data->current_image_index == NULL) return;

	MetadataTask task = get_metadata_task_from_button(btn, "load_from_img_preview");

	if (data->image_files->len > 0 && *data->current_image_index >= 0 &&
	(guint)*data->current_image_index < data->image_files->len) {
		g_autofree gchar *img_path = g_strdup(g_ptr_array_index(data->image_files, (guint)*data->current_image_index));

		if (img_path != NULL && check_file_exists(img_path, 0) == 1) {
			set_png_metadata(img_path, task, data);
		} else {
			g_printerr("Failed to get image path.\n");
		}
	} else {
		g_printerr("No images in the 'output' directory, using default image.\n");
		if (data->main_overlay) {
			show_toast_notification(GTK_OVERLAY(data->main_overlay), "No images in the 'output' directory.", FALSE, FALSE);
		}
		set_png_metadata(DEFAULT_IMG_PATH, task, data);
	}

	GtkWidget *menu_btn_popover = gtk_widget_get_ancestor(btn, GTK_TYPE_POPOVER);
	if (menu_btn_popover && gtk_popover_get_autohide(GTK_POPOVER(menu_btn_popover))) {
		gtk_popover_popdown(GTK_POPOVER(menu_btn_popover));
	}
}

void load_from_img_btn_cb(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	LoadPNGData *data = user_data;
	if (!data || !data->win) return;

	GtkWindow *win = GTK_WINDOW(data->win);

	#if GTK_CHECK_VERSION(4, 10, 0)
		GtkFileDialog *load_img_dialog = gtk_file_dialog_new();
		gtk_file_dialog_set_title(load_img_dialog, "Choose the image:");
		gtk_file_dialog_set_modal(load_img_dialog, TRUE);

		GtkFileFilter *load_img_filter = gtk_file_filter_new();
		gtk_file_filter_add_suffix(load_img_filter, "png");
		gtk_file_filter_set_name(load_img_filter, "PNG");

		GListStore *filter_list_store = g_list_store_new(GTK_TYPE_FILE_FILTER);
		g_list_store_append(filter_list_store, load_img_filter);
		gtk_file_dialog_set_filters(load_img_dialog, G_LIST_MODEL(filter_list_store));

		if (data->cancellable) {
			g_cancellable_cancel(data->cancellable);
			g_clear_object(&data->cancellable);
		}

		data->cancellable = g_cancellable_new();

		OpenPNGDialogContext *ctx = g_new0(OpenPNGDialogContext, 1);
		ctx->data = data;
		ctx->cancellable = g_object_ref(data->cancellable);
		ctx->win = data->win;
		g_object_add_weak_pointer(G_OBJECT(ctx->win), (gpointer *)&ctx->win);

		gtk_file_dialog_open(load_img_dialog, win, data->cancellable, read_png_metadata, ctx);

		g_object_unref(filter_list_store);
		g_object_unref(load_img_filter);
		g_object_unref(load_img_dialog);
	#else
		GtkWidget *load_img_dialog = gtk_file_chooser_dialog_new("Choose the image:",
			win,
			GTK_FILE_CHOOSER_ACTION_OPEN,
			"Cancel",
			GTK_RESPONSE_CANCEL,
			"Open",
			GTK_RESPONSE_ACCEPT,
			NULL);

		gtk_window_set_modal(GTK_WINDOW(load_img_dialog), TRUE);
		gtk_window_set_destroy_with_parent(GTK_WINDOW(load_img_dialog), TRUE);

		GtkFileFilter *load_img_filter = gtk_file_filter_new();
		gtk_file_filter_set_name(load_img_filter, "PNG");
		gtk_file_filter_add_pattern(load_img_filter, "*.png");
		gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(load_img_dialog), load_img_filter);
		g_object_unref(load_img_filter);

		g_signal_connect(load_img_dialog, "response", G_CALLBACK(read_png_metadata_deprecated), user_data);
		gtk_window_present(GTK_WINDOW(load_img_dialog));
	#endif
}

void load_img2img_btn_cb(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	LoadImg2ImgData *data = user_data;
	if (!data || !data->win) return;

	GtkWindow *win = GTK_WINDOW(data->win);

	#if GTK_CHECK_VERSION(4, 10, 0)
		GtkFileDialog *load_img_dialog = gtk_file_dialog_new();
		gtk_file_dialog_set_title(load_img_dialog, "Choose the image file:");
		gtk_file_dialog_set_modal(load_img_dialog, TRUE);

		GtkFileFilter *load_img_filter = gtk_file_filter_new();
		gtk_file_filter_set_name(load_img_filter, "Images (*.png, *.jpg)");
		gtk_file_filter_add_suffix(load_img_filter, "png");
		gtk_file_filter_add_suffix(load_img_filter, "jpg");
		gtk_file_filter_add_suffix(load_img_filter, "jpeg");

		GListStore *filter_list_store = g_list_store_new(GTK_TYPE_FILE_FILTER);
		g_list_store_append(filter_list_store, load_img_filter);
		gtk_file_dialog_set_filters(load_img_dialog, G_LIST_MODEL(filter_list_store));

		if (data->cancellable) {
			g_cancellable_cancel(data->cancellable);
			g_clear_object(&data->cancellable);
		}

		data->cancellable = g_cancellable_new();

		OpenImg2ImgDialogContext *ctx = g_new0(OpenImg2ImgDialogContext, 1);
		ctx->data = data;
		ctx->cancellable = g_object_ref(data->cancellable);
		ctx->win = data->win;
		g_object_add_weak_pointer(G_OBJECT(ctx->win), (gpointer *)&ctx->win);

		gtk_file_dialog_open(load_img_dialog, win, data->cancellable, set_file_path, ctx);

		g_object_unref(filter_list_store);
		g_object_unref(load_img_filter);
		g_object_unref(load_img_dialog);
	#else
		GtkWidget *load_img_dialog = gtk_file_chooser_dialog_new("Choose the image file:",
			win,
			GTK_FILE_CHOOSER_ACTION_OPEN,
			"Cancel",
			GTK_RESPONSE_CANCEL,
			"Open",
			GTK_RESPONSE_ACCEPT,
			NULL);

		gtk_window_set_modal(GTK_WINDOW(load_img_dialog), TRUE);
		gtk_window_set_destroy_with_parent(GTK_WINDOW(load_img_dialog), TRUE);

		GtkFileFilter *load_img_filter = gtk_file_filter_new();
		gtk_file_filter_set_name(load_img_filter, "Images (*.png, *.jpg)");
		gtk_file_filter_add_pattern(load_img_filter, "*.png");
		gtk_file_filter_add_pattern(load_img_filter, "*.jpg");
		gtk_file_filter_add_pattern(load_img_filter, "*.jpeg");
		gtk_file_chooser_add_filter(GTK_FILE_CHOOSER(load_img_dialog), load_img_filter);
		g_object_unref(load_img_filter);

		g_signal_connect(load_img_dialog, "response", G_CALLBACK(set_file_path_deprecated), user_data);
		gtk_window_present(GTK_WINDOW(load_img_dialog));
	#endif
}

void set_current_preview_to_img2img(GtkWidget *btn, gpointer user_data)
{
	(void)btn;
	LoadImg2ImgFromPreviewData *data = user_data;
	if (!data || !data->image_files || !data->current_image_index) return;

	if (data->image_files->len > 0 && *data->current_image_index >= 0 &&
	(guint)*data->current_image_index < data->image_files->len) {
		const char *path = g_ptr_array_index(data->image_files, (guint)*data->current_image_index);

		if (path != NULL && check_file_exists(path, 0) == 1) {
			GError *tex_err = NULL;
			if (!set_img2img_texture_from_path(path, data->img2img_file_path, data->image_wgt,
			    data->img2img_visibility_toggle_btn, data->inpaint_check,
			    data->overlay_img2img, data->main_overlay, &tex_err)) {
				g_printerr("Error loading current preview image into img2img: %s\n", tex_err ? tex_err->message : "Unknown error");
				g_clear_error(&tex_err);
			}
		} else {
			g_printerr("Error loading current preview image into img2img.\n");
		}
	}
}
