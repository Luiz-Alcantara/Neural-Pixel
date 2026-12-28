#include <glib/gstdio.h>
#include "constants.h"
#include "file_utils.h"
#include "preview_trash.h"
#include "png_utils.h"
#include "structs.h"
#include "thumbnails.h"

gboolean on_preview_info_scroll(GtkEventControllerScroll *controller, gdouble dx, gdouble dy, gpointer user_data)
{
	(void)controller;
	(void)dx;
	(void)dy;
	(void)user_data;
	return TRUE;
}

void set_preview_gallery_panel_revealed(GtkWidget *revealer, gboolean reveal);

void set_preview_info_panel_revealed(GtkWidget *revealer, gboolean reveal)
{
	if (revealer == NULL) return;

	if (reveal) {
		GtkWidget *sibling = g_object_get_data(G_OBJECT(revealer), "sibling-revealer");
		if (sibling != NULL && gtk_revealer_get_reveal_child(GTK_REVEALER(sibling))) {
			set_preview_gallery_panel_revealed(sibling, FALSE);
		}
	}

	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), reveal);

	GtkWidget *btn = g_object_get_data(G_OBJECT(revealer), "toggle-btn");
	if (btn != NULL) {
		gtk_widget_set_tooltip_text(btn, reveal ? "Hide image metadata." : "Show image metadata.");
	}
}

static GdkTexture *load_gallery_placeholder_texture(const char *path)
{
	GdkPixbuf *pixbuf = gdk_pixbuf_new_from_file_at_scale(path, 128, 128, TRUE, NULL);
	if (pixbuf == NULL) return NULL;
	GdkTexture *texture = get_texture_from_pixbuf(pixbuf);
	g_object_unref(pixbuf);
	return texture;
}

static void sync_preview_gallery_store(PreviewGalleryData *gallery_d)
{
	if (gallery_d == NULL || gallery_d->preview_d == NULL ||
	gallery_d->preview_d->image_files == NULL || gallery_d->store == NULL) {
		return;
	}

	GPtrArray *files = gallery_d->preview_d->image_files;
	guint old_len = g_list_model_get_n_items(G_LIST_MODEL(gallery_d->store));
	gboolean changed = (old_len != files->len);

	if (!changed) {
		for (guint i = 0; i < files->len; i++) {
			const char *existing = gtk_string_list_get_string(gallery_d->store, i);
			const char *target = g_ptr_array_index(files, files->len - 1 - i);
			if (g_strcmp0(existing, target) != 0) {
				changed = TRUE;
				break;
			}
		}
	}

	if (changed) {
		const char **items = g_new0(const char *, (gsize)files->len + 1);
		for (guint i = 0; i < files->len; i++) {
			items[i] = g_ptr_array_index(files, files->len - 1 - i);
		}
		gtk_string_list_splice(gallery_d->store, 0, old_len, items);
		g_free(items);
	}

	if (gallery_d->stack != NULL) {
		const char *target_child = (files->len > 0) ? "grid" : "empty";
		if (g_strcmp0(gtk_stack_get_visible_child_name(GTK_STACK(gallery_d->stack)), target_child) != 0) {
			gtk_stack_set_visible_child_name(GTK_STACK(gallery_d->stack), target_child);
		}
	}
}

void set_preview_gallery_panel_revealed(GtkWidget *revealer, gboolean reveal)
{
	if (revealer == NULL) return;

	if (reveal) {
		GtkWidget *sibling = g_object_get_data(G_OBJECT(revealer), "sibling-revealer");
		if (sibling != NULL && gtk_revealer_get_reveal_child(GTK_REVEALER(sibling))) {
			set_preview_info_panel_revealed(sibling, FALSE);
		}

		PreviewGalleryData *gallery_d = g_object_get_data(G_OBJECT(revealer), "gallery-data");
		if (gallery_d != NULL) {
			preview_rescan_outputs(gallery_d->preview_d);
			sync_preview_gallery_store(gallery_d);
		}
	}

	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), reveal);

	GtkWidget *btn = g_object_get_data(G_OBJECT(revealer), "toggle-btn");
	if (btn != NULL) {
		gtk_widget_set_tooltip_text(btn, reveal ? "Hide image gallery." : "Show image gallery.");
	}
}

static void on_gallery_thumb_clicked(GtkButton *btn, gpointer user_data)
{
	GtkListItem *item = GTK_LIST_ITEM(user_data);
	PreviewGalleryData *gallery_d = g_object_get_data(G_OBJECT(btn), "gallery-data");
	if (gallery_d == NULL || item == NULL) return;

	GtkStringObject *obj = gtk_list_item_get_item(item);
	if (obj == NULL) return;

	const char *path = gtk_string_object_get_string(obj);
	if (path == NULL) return;

	preview_select_image_by_path(gallery_d->preview_d, path);
	set_preview_gallery_panel_revealed(gallery_d->revealer, FALSE);
}

static void gallery_factory_setup_cb(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer user_data)
{
	(void)factory;
	PreviewGalleryData *gallery_d = user_data;

	gtk_list_item_set_selectable(item, FALSE);
	gtk_list_item_set_activatable(item, FALSE);

	GtkWidget *btn = gtk_button_new();
	gtk_widget_add_css_class(btn, "gallery_thumb_btn");
	gtk_widget_set_focusable(btn, FALSE);
	gtk_widget_set_halign(btn, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(btn, GTK_ALIGN_CENTER);

	GtkWidget *pic = gtk_picture_new();
	gtk_picture_set_can_shrink(GTK_PICTURE(pic), TRUE);
	gtk_picture_set_content_fit(GTK_PICTURE(pic), GTK_CONTENT_FIT_CONTAIN);

	GtkWidget *pic_frame = gtk_scrolled_window_new();
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(pic_frame), GTK_POLICY_NEVER, GTK_POLICY_NEVER);
	gtk_scrolled_window_set_min_content_width(GTK_SCROLLED_WINDOW(pic_frame), 128);
	gtk_scrolled_window_set_max_content_width(GTK_SCROLLED_WINDOW(pic_frame), 128);
	gtk_scrolled_window_set_min_content_height(GTK_SCROLLED_WINDOW(pic_frame), 128);
	gtk_scrolled_window_set_max_content_height(GTK_SCROLLED_WINDOW(pic_frame), 128);
	gtk_widget_set_size_request(pic_frame, 128, 128);
	gtk_widget_set_can_target(pic_frame, FALSE);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(pic_frame), pic);

	gtk_button_set_child(GTK_BUTTON(btn), pic_frame);
	g_object_set_data(G_OBJECT(btn), "thumb-pic", pic);
	g_object_set_data(G_OBJECT(btn), "gallery-data", gallery_d);
	g_signal_connect(btn, "clicked", G_CALLBACK(on_gallery_thumb_clicked), item);

	gtk_list_item_set_child(item, btn);
}

static void gallery_factory_bind_cb(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer user_data)
{
	(void)factory;
	PreviewGalleryData *gallery_d = user_data;
	GtkStringObject *obj = gtk_list_item_get_item(item);
	if (obj == NULL) return;

	const char *path = gtk_string_object_get_string(obj);
	GtkWidget *btn = gtk_list_item_get_child(item);
	GtkWidget *pic = btn ? g_object_get_data(G_OBJECT(btn), "thumb-pic") : NULL;

	if (btn != NULL) {
		gchar *basename = path ? g_path_get_basename(path) : NULL;
		gtk_widget_set_tooltip_text(btn, basename);
		g_free(basename);
	}

	if (pic != NULL) {
		thumb_bind_for_item(item, pic, path,
			gallery_d ? gallery_d->loading_texture : NULL,
			gallery_d ? gallery_d->empty_texture : NULL);
	}
}

static void gallery_factory_unbind_cb(GtkSignalListItemFactory *factory, GtkListItem *item, gpointer user_data)
{
	(void)factory;
	(void)user_data;
	GtkWidget *btn = gtk_list_item_get_child(item);
	GtkWidget *pic = btn ? g_object_get_data(G_OBJECT(btn), "thumb-pic") : NULL;
	if (btn != NULL) {
		gtk_widget_set_tooltip_text(btn, NULL);
	}
	thumb_unbind_for_item(item, pic);
}

static void on_preview_gallery_destroy(gpointer user_data)
{
	PreviewGalleryData *gallery_d = user_data;
	if (gallery_d == NULL) return;

	g_clear_object(&gallery_d->store);
	g_clear_object(&gallery_d->empty_texture);
	g_clear_object(&gallery_d->loading_texture);
	g_free(gallery_d);
}

GtkWidget *create_preview_gallery_panel(PreviewImageData *preview_d, GtkWidget *gallery_btn, GtkWidget *preview_info_revealer)
{
	GtkWidget *revealer = gtk_revealer_new();
	gtk_revealer_set_transition_type(GTK_REVEALER(revealer), GTK_REVEALER_TRANSITION_TYPE_SLIDE_RIGHT);
	gtk_revealer_set_transition_duration(GTK_REVEALER(revealer), 250);
	gtk_revealer_set_reveal_child(GTK_REVEALER(revealer), FALSE);
	gtk_widget_set_halign(revealer, GTK_ALIGN_START);
	gtk_widget_set_valign(revealer, GTK_ALIGN_FILL);

	GtkWidget *panel_box = gtk_box_new(GTK_ORIENTATION_VERTICAL, MEDIUM_SPACING);
	gtk_widget_add_css_class(panel_box, "left_box");
	gtk_widget_add_css_class(panel_box, "inner_box");
	gtk_widget_set_size_request(panel_box, 456, -1);
	gtk_widget_set_vexpand(panel_box, TRUE);
	gtk_widget_set_margin_top(panel_box, MEDIUM_SPACING);
	gtk_widget_set_margin_bottom(panel_box, MEDIUM_SPACING);
	gtk_widget_set_margin_start(panel_box, MEDIUM_SPACING);

	GtkEventController *gallery_scroll = gtk_event_controller_scroll_new(GTK_EVENT_CONTROLLER_SCROLL_BOTH_AXES);
	g_signal_connect(gallery_scroll, "scroll", G_CALLBACK(on_preview_info_scroll), NULL);
	gtk_widget_add_controller(panel_box, gallery_scroll);

	PreviewGalleryData *gallery_d = g_new0(PreviewGalleryData, 1);
	gallery_d->preview_d = preview_d;
	gallery_d->revealer = revealer;
	gallery_d->store = gtk_string_list_new(NULL);
	gallery_d->empty_texture = load_gallery_placeholder_texture(EMPTY_IMG_PATH);
	gallery_d->loading_texture = load_gallery_placeholder_texture(LOADING_IMG_PATH);

	GtkListItemFactory *factory = gtk_signal_list_item_factory_new();
	g_signal_connect(factory, "setup", G_CALLBACK(gallery_factory_setup_cb), gallery_d);
	g_signal_connect(factory, "bind", G_CALLBACK(gallery_factory_bind_cb), gallery_d);
	g_signal_connect(factory, "unbind", G_CALLBACK(gallery_factory_unbind_cb), NULL);

	GtkNoSelection *selection = gtk_no_selection_new(G_LIST_MODEL(g_object_ref(gallery_d->store)));
	GtkWidget *grid_view = gtk_grid_view_new(GTK_SELECTION_MODEL(selection), factory);
	gtk_widget_add_css_class(grid_view, "gallery_gridview");
	gtk_orientable_set_orientation(GTK_ORIENTABLE(grid_view), GTK_ORIENTATION_VERTICAL);
	gtk_grid_view_set_min_columns(GTK_GRID_VIEW(grid_view), 3);
	gtk_grid_view_set_max_columns(GTK_GRID_VIEW(grid_view), 3);
	gtk_widget_set_hexpand(grid_view, TRUE);
	gtk_widget_set_vexpand(grid_view, TRUE);

	GtkWidget *scrolled = gtk_scrolled_window_new();
	//gtk_widget_add_css_class(scrolled, "img_preview_box");
	gtk_scrolled_window_set_policy(GTK_SCROLLED_WINDOW(scrolled), GTK_POLICY_NEVER, GTK_POLICY_AUTOMATIC);
	gtk_widget_set_vexpand(scrolled, TRUE);
	gtk_widget_set_margin_top(scrolled, SMALL_SPACING);
	gtk_widget_set_margin_bottom(scrolled, SMALL_SPACING);
	gtk_widget_set_margin_start(scrolled, SMALL_SPACING);
	gtk_widget_set_margin_end(scrolled, SMALL_SPACING);
	gtk_scrolled_window_set_child(GTK_SCROLLED_WINDOW(scrolled), grid_view);

	GtkWidget *empty_label = gtk_label_new("No images in outputs.");
	gtk_widget_add_css_class(empty_label, "info_label");
	gtk_widget_set_halign(empty_label, GTK_ALIGN_CENTER);
	gtk_widget_set_valign(empty_label, GTK_ALIGN_CENTER);

	GtkWidget *stack = gtk_stack_new();
	gtk_widget_set_vexpand(stack, TRUE);
	gtk_stack_add_named(GTK_STACK(stack), scrolled, "grid");
	gtk_stack_add_named(GTK_STACK(stack), empty_label, "empty");
	gallery_d->stack = stack;

	gtk_box_append(GTK_BOX(panel_box), stack);
	gtk_revealer_set_child(GTK_REVEALER(revealer), panel_box);

	g_object_set_data_full(G_OBJECT(revealer), "gallery-data", gallery_d, on_preview_gallery_destroy);
	g_object_set_data(G_OBJECT(revealer), "toggle-btn", gallery_btn);
	g_object_set_data(G_OBJECT(revealer), "sibling-revealer", preview_info_revealer);

	if (preview_info_revealer != NULL) {
		g_object_set_data(G_OBJECT(preview_info_revealer), "sibling-revealer", revealer);
	}

	return revealer;
}

void refresh_preview_gallery(PreviewImageData *preview_d)
{
	if (preview_d == NULL || preview_d->gallery_revealer == NULL) return;
	if (!gtk_revealer_get_reveal_child(GTK_REVEALER(preview_d->gallery_revealer))) return;

	PreviewGalleryData *gallery_d = g_object_get_data(G_OBJECT(preview_d->gallery_revealer), "gallery-data");
	sync_preview_gallery_store(gallery_d);
}
