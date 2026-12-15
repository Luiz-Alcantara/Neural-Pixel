#ifndef GENERATE_CB_H
#define GENERATE_CB_H

#include "structs.h"

void init_sd_logging(AppStartData *app_data);
void dgl_run_task_free(gpointer ptr);
void prepare_gen_data(GtkWidget *gen_btn, gpointer user_data);

#endif
