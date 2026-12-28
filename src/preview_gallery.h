#ifndef PREVIEW_GALLERY_H
#define PREVIEW_GALLERY_H

#include <gtk/gtk.h>

GtkWidget *create_preview_gallery_panel(PreviewImageData *preview_d, GtkWidget *gallery_btn, GtkWidget *preview_info_revealer);

gboolean on_preview_info_scroll(GtkEventControllerScroll *controller, gdouble dx, gdouble dy, gpointer user_data);

void refresh_preview_gallery(PreviewImageData *preview_d);

void set_preview_info_panel_revealed(GtkWidget *revealer, gboolean reveal);

void set_preview_gallery_panel_revealed(GtkWidget *revealer, gboolean reveal);

#endif // PREVIEW_GALLERY_H
