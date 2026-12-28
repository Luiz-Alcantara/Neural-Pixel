#ifndef THUMBNAILS_H
#define THUMBNAILS_H

#include <gtk/gtk.h>

void thumb_bind_for_item(GtkListItem *item, GtkWidget *picture, const char *file_path, GdkTexture *loading_texture, GdkTexture *empty_texture);

void thumb_unbind_for_item(GtkListItem *item, GtkWidget *picture);

#endif
