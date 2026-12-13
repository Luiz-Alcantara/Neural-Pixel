#ifndef PNG_UTILS_H
#define PNG_UTILS_H

#include <gtk/gtk.h>
#include <stdint.h>
#include "structs.h"

PNGMDData *png_metadata_new(void);

void png_metadata_free(PNGMDData *meta);

void png_metadata_add(PNGMDData *meta, const gchar *keyword, gchar *content);

void png_metadata_add_gstring(PNGMDData *meta, const gchar *keyword, GString *content);

gboolean png_metadata_save(const gchar *image_path, const PNGMDData *meta, GError **error);

int get_png_dimensions(const char *filename, uint32_t *w, uint32_t *h);

GdkTexture *get_texture_from_pixbuf(GdkPixbuf *pixbuf);

void load_metadata_from_favorites(GtkWidget *btn, gpointer user_data);

void load_from_img_preview(GtkWidget *btn, gpointer user_data);

void load_from_img_btn_cb(GtkWidget *btn, gpointer user_data);

void load_img2img_btn_cb(GtkWidget *btn, gpointer user_data);

void set_current_preview_to_img2img(GtkWidget *btn, gpointer user_data);

void update_preview_metadata(PreviewImageData *data);

#endif
