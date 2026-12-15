#ifndef CMD_GENERATOR_H
#define CMD_GENERATOR_H

#include "structs.h"

char *gen_dgl_script(GenerationSnapshotData *data, char **cache_key_out);
char *gen_upscale_dgl_script(const GenerationSnapshotData *data, const char *input, const char *output);

#endif
