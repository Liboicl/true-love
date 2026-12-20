// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_CONFIG_H
#define TL_CONFIG_H

#include "renderer.h"

typedef struct {
    tl_scale_mode scaling;
} tl_config;

void config_defaults(tl_config *config);
int config_load(tl_config *config, const char *path);
int config_save(const tl_config *config, const char *path);

#endif