#include <gtk/gtk.h>
#include <glib/gstdio.h>
#include <gio/gio.h>
#ifndef _WIN32
#include <fcntl.h>
#include <unistd.h>
#endif
#include "png_utils.h"
#include "thumbnails.h"

#define THUMB_SIZE           128
#define THUMB_MAX_FILE_SIZE  (100LL * 1024 * 1024)
#define THUMB_MAX_DIMENSION  16384
#define THUMB_MAX_PIXELS     (64ULL * 1024 * 1024)

#ifndef _WIN32
typedef struct {
	GtkWidget *picture;
	GdkTexture *empty_texture;
	char *path;
	GCancellable *cancellable;
	guint timeout_id;
} ThumbRequest;

typedef struct {
	GtkWidget *picture;
	GdkTexture *empty_texture;
	GCancellable *cancellable;
} ThumbCallbackData;

static void thumb_callback_data_free(ThumbCallbackData *cb)
{
	if (!cb) return;
	g_clear_object(&cb->picture);
	g_clear_object(&cb->empty_texture);
	g_clear_object(&cb->cancellable);
	g_free(cb);
}

static char *thumb_cache_path(const char *uri)
{
	g_autofree char *md5_sum = g_compute_checksum_for_string(G_CHECKSUM_MD5, uri, -1);
	g_autofree char *filename = g_strconcat(md5_sum, ".png", NULL);
	return g_build_filename(g_get_user_cache_dir(), "thumbnails", "normal", filename, NULL);
}

static GdkPixbuf *thumb_load_cached(const char *thumb_path, guint64 mtime, guint64 file_size)
{
	if (!g_file_test(thumb_path, G_FILE_TEST_IS_REGULAR)) return NULL;

	g_autoptr(GdkPixbuf) pixbuf = gdk_pixbuf_new_from_file(thumb_path, NULL);
	if (!pixbuf) {
		g_unlink(thumb_path);
		return NULL;
	}

	g_autofree char *expected_mtime = g_strdup_printf("%" G_GUINT64_FORMAT, mtime);
	const char *saved_mtime = gdk_pixbuf_get_option(pixbuf, "tEXt::Thumb::MTime");
	if (g_strcmp0(saved_mtime, expected_mtime) != 0) {
		return NULL;
	}

	const char *saved_size = gdk_pixbuf_get_option(pixbuf, "tEXt::Thumb::Size");
	if (saved_size && file_size > 0) {
		g_autofree char *expected_size = g_strdup_printf("%" G_GUINT64_FORMAT, file_size);
		if (g_strcmp0(saved_size, expected_size) != 0) {
			return NULL;
		}
	}

	return g_steal_pointer(&pixbuf);
}

static GdkPixbuf *thumb_generate(GFile *file, const char *file_path, const char *uri, const char *thumb_path, guint64 mtime, guint64 file_size, GCancellable *cancellable)
{
	if (g_cancellable_is_cancelled(cancellable)) return NULL;

	int img_w = 0;
	int img_h = 0;
	GdkPixbufFormat *fmt = gdk_pixbuf_get_file_info(file_path, &img_w, &img_h);
	if (!fmt || img_w <= 0 || img_h <= 0 ||
	img_w > THUMB_MAX_DIMENSION || img_h > THUMB_MAX_DIMENSION ||
	(guint64)img_w * (guint64)img_h > THUMB_MAX_PIXELS) {
		return NULL;
	}

	if (g_cancellable_is_cancelled(cancellable)) return NULL;

	g_autoptr(GFileInputStream) stream = g_file_read(file, cancellable, NULL);
	if (!stream) return NULL;

	g_autoptr(GdkPixbuf) raw_pixbuf = gdk_pixbuf_new_from_stream_at_scale(
		G_INPUT_STREAM(stream), THUMB_SIZE, THUMB_SIZE, TRUE, cancellable, NULL);
	g_input_stream_close(G_INPUT_STREAM(stream), NULL, NULL);
	if (!raw_pixbuf || g_cancellable_is_cancelled(cancellable)) return NULL;

	GdkPixbuf *oriented = gdk_pixbuf_apply_embedded_orientation(raw_pixbuf);
	GdkPixbuf *pixbuf = oriented ? oriented : g_object_ref(raw_pixbuf);

	g_autofree char *cache_dir = g_path_get_dirname(thumb_path);
	if (g_mkdir_with_parents(cache_dir, 0700) == 0 && !g_cancellable_is_cancelled(cancellable)) {
		g_autofree char *tmp_template = g_build_filename(cache_dir, ".thumb-XXXXXX.png", NULL);
		gint tmp_fd = g_mkstemp_full(tmp_template, O_RDWR | O_CREAT | O_EXCL, 0600);
		if (tmp_fd >= 0) {
			close(tmp_fd);
			g_autofree char *mtime_str = g_strdup_printf("%" G_GUINT64_FORMAT, mtime);
			g_autofree char *size_str = g_strdup_printf("%" G_GUINT64_FORMAT, file_size);
			if (gdk_pixbuf_save(pixbuf, tmp_template, "png", NULL,
				"tEXt::Thumb::URI", uri,
				"tEXt::Thumb::MTime", mtime_str,
				"tEXt::Thumb::Size", size_str,
				NULL)) {
				if (g_rename(tmp_template, thumb_path) != 0) {
					g_unlink(tmp_template);
				}
			} else {
				g_unlink(tmp_template);
			}
		}
	}

	return pixbuf;
}

static GdkPixbuf *generate_or_load_cached_thumbnail(const char *file_path, GCancellable *cancellable)
{
	if (!file_path || g_cancellable_is_cancelled(cancellable)) return NULL;

	g_autoptr(GFile) file = g_file_new_for_path(file_path);
	g_autoptr(GFileInfo) info = g_file_query_info(file,
		G_FILE_ATTRIBUTE_STANDARD_TYPE ","
		G_FILE_ATTRIBUTE_STANDARD_SIZE ","
		G_FILE_ATTRIBUTE_TIME_MODIFIED ","
		G_FILE_ATTRIBUTE_ACCESS_CAN_READ,
		G_FILE_QUERY_INFO_NONE, cancellable, NULL);

	if (!info || g_cancellable_is_cancelled(cancellable)) return NULL;
	if (g_file_info_get_file_type(info) != G_FILE_TYPE_REGULAR) return NULL;
	if (g_file_info_has_attribute(info, G_FILE_ATTRIBUTE_ACCESS_CAN_READ) &&
	!g_file_info_get_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_READ)) {
		return NULL;
	}

	goffset fsize = g_file_info_get_size(info);
	if (fsize <= 0 || fsize > THUMB_MAX_FILE_SIZE) return NULL;

	guint64 mtime = g_file_info_get_attribute_uint64(info, G_FILE_ATTRIBUTE_TIME_MODIFIED);
	guint64 file_size = (guint64)fsize;

	g_autofree char *uri = g_file_get_uri(file);
	if (!uri) return NULL;
	g_autofree char *thumb_path = thumb_cache_path(uri);

	GdkPixbuf *pixbuf = thumb_load_cached(thumb_path, mtime, file_size);
	if (pixbuf) {
		if (g_cancellable_is_cancelled(cancellable)) {
			g_object_unref(pixbuf);
			return NULL;
		}
		return pixbuf;
	}
	if (g_cancellable_is_cancelled(cancellable)) return NULL;

	return thumb_generate(file, file_path, uri, thumb_path, mtime, file_size, cancellable);
}

static void load_thumbnail_thread(GTask *task, gpointer source_object, gpointer task_data, GCancellable *cancellable)
{
	(void)source_object;
	const char *file_path = task_data;

	if (g_cancellable_is_cancelled(cancellable)) {
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_CANCELLED, "Operation cancelled");
		return;
	}

	GdkPixbuf *pixbuf = generate_or_load_cached_thumbnail(file_path, cancellable);
	if (!pixbuf || g_cancellable_is_cancelled(cancellable)) {
		g_clear_object(&pixbuf);
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "Failed to load thumbnail");
		return;
	}

	GdkTexture *texture = get_texture_from_pixbuf(pixbuf);
	g_object_unref(pixbuf);

	if (texture && !g_cancellable_is_cancelled(cancellable)) {
		g_task_return_pointer(task, texture, g_object_unref);
	} else {
		g_clear_object(&texture);
		g_task_return_new_error(task, G_IO_ERROR, G_IO_ERROR_FAILED, "Failed to create thumbnail texture");
	}
}

static void on_thumbnail_loaded(GObject *source_object, GAsyncResult *res, gpointer user_data)
{
	(void)source_object;
	ThumbCallbackData *cb = user_data;
	GError *error = NULL;
	GdkTexture *texture = g_task_propagate_pointer(G_TASK(res), &error);

	gboolean still_active = (!g_cancellable_is_cancelled(cb->cancellable) &&
		GTK_IS_PICTURE(cb->picture) &&
		g_object_get_data(G_OBJECT(cb->picture), "active-thumb-can") == cb->cancellable);

	if (texture) {
		if (still_active) {
			gtk_picture_set_paintable(GTK_PICTURE(cb->picture), GDK_PAINTABLE(texture));
		}
		g_object_unref(texture);
	} else if (still_active && cb->empty_texture) {
		gtk_picture_set_paintable(GTK_PICTURE(cb->picture), GDK_PAINTABLE(cb->empty_texture));
	}

	g_clear_error(&error);
	thumb_callback_data_free(cb);
}

static void thumb_request_free(ThumbRequest *req)
{
	if (!req) return;
	if (req->timeout_id) {
		g_source_remove(req->timeout_id);
		req->timeout_id = 0;
	}
	if (req->picture && g_object_get_data(G_OBJECT(req->picture), "active-thumb-can") == req->cancellable) {
		g_object_set_data(G_OBJECT(req->picture), "active-thumb-can", NULL);
	}
	if (req->cancellable) {
		g_cancellable_cancel(req->cancellable);
		g_clear_object(&req->cancellable);
	}
	g_clear_object(&req->picture);
	g_clear_object(&req->empty_texture);
	g_free(req->path);
	g_free(req);
}

static gboolean thumb_request_start(gpointer user_data)
{
	ThumbRequest *req = user_data;
	req->timeout_id = 0;

	if (g_cancellable_is_cancelled(req->cancellable)) {
		return G_SOURCE_REMOVE;
	}

	ThumbCallbackData *cb = g_new0(ThumbCallbackData, 1);
	cb->picture = g_object_ref(req->picture);
	cb->empty_texture = req->empty_texture ? g_object_ref(req->empty_texture) : NULL;
	cb->cancellable = g_object_ref(req->cancellable);

	GTask *task = g_task_new(NULL, req->cancellable, on_thumbnail_loaded, cb);
	g_task_set_task_data(task, g_strdup(req->path), g_free);
	g_task_run_in_thread(task, load_thumbnail_thread);
	g_object_unref(task);

	return G_SOURCE_REMOVE;
}
#endif

void thumb_bind_for_item(GtkListItem *item, GtkWidget *picture, const char *file_path, GdkTexture *loading_texture, GdkTexture *empty_texture)
{
	if (!item || !picture) return;

	g_object_set_data(G_OBJECT(item), "thumbnail-request", NULL);
	g_object_set_data(G_OBJECT(picture), "active-thumb-can", NULL);

	if (!file_path || file_path[0] == '\0') {
		gtk_picture_set_paintable(GTK_PICTURE(picture), empty_texture ? GDK_PAINTABLE(empty_texture) : NULL);
		return;
	}

#ifdef _WIN32
	(void)loading_texture;
	gtk_picture_set_paintable(GTK_PICTURE(picture), empty_texture ? GDK_PAINTABLE(empty_texture) : NULL);
	return;
#else
	gtk_picture_set_paintable(GTK_PICTURE(picture), loading_texture ? GDK_PAINTABLE(loading_texture) : NULL);

	ThumbRequest *req = g_new0(ThumbRequest, 1);
	req->picture = g_object_ref(picture);
	req->empty_texture = empty_texture ? g_object_ref(empty_texture) : NULL;
	req->path = g_strdup(file_path);
	req->cancellable = g_cancellable_new();
	g_object_set_data(G_OBJECT(picture), "active-thumb-can", req->cancellable);
	req->timeout_id = g_timeout_add(80, thumb_request_start, req);
	g_object_set_data_full(G_OBJECT(item), "thumbnail-request", req, (GDestroyNotify)thumb_request_free);
#endif
}

void thumb_unbind_for_item(GtkListItem *item, GtkWidget *picture)
{
	if (item) {
		g_object_set_data(G_OBJECT(item), "thumbnail-request", NULL);
	}
	if (picture) {
		g_object_set_data(G_OBJECT(picture), "active-thumb-can", NULL);
		gtk_picture_set_paintable(GTK_PICTURE(picture), NULL);
	}
}
