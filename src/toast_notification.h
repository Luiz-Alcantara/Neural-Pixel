#ifndef TOAST_NOTIFICATION_H
#define TOAST_NOTIFICATION_H

void set_toast_sound_enabled(gboolean enabled);

gboolean get_toast_sound_enabled(void);

void show_toast_notification(GtkOverlay *overlay, const char *msg_text, gboolean play_sound, gboolean success);

#endif // TOAST_NOTIFICATION_H
