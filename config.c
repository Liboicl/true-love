// SPDX-License-Identifier: GPL-2.0-or-later
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "config.h"

static char *trim(char *s)
{
    char *end;

    while (isspace((unsigned char)*s)) s++;

    end = s + strlen(s);

    while (end > s && isspace((unsigned char)end[-1])){
        *--end = '\0';
	}

    return s;
}

void config_defaults(tl_config *config)
{
#if defined(__SWITCH__) || defined(__ANDROID__)
    config->scaling = TL_SCALE_ASPECT;
#else
    config->scaling = TL_SCALE_INTEGER;
#endif
}

int config_load(tl_config *config, const char *path)
{
    FILE *fp;
    char line[256];
    int video = 0;

    config_defaults(config);

    fp = fopen(path, "r");

    if (!fp) return -1;

    while (fgets(line, sizeof line, fp)) {
        char *s = trim(line);
        char *key;
        char *value;

        if (!*s || *s == ';' || *s == '#') continue;

        if (*s == '[') {
            video = strcmp(s, "[video]") == 0;
            continue;
        }

        if (!video) continue;

        value = strchr(s, '=');

        if (!value) continue;

        *value++ = '\0';

        key = trim(s);
        value = trim(value);

        if (strcmp(key, "scaling") == 0) {
            if (strcmp(value, "integer") == 0){
                config->scaling = TL_SCALE_INTEGER;
            }else if (strcmp(value, "aspect") == 0){
                config->scaling = TL_SCALE_ASPECT;
            }else if (strcmp(value, "stretch") == 0){
                config->scaling = TL_SCALE_STRETCH;
			}
        }
    }

    return fclose(fp);
}

int config_save(const tl_config *config, const char *path)
{
    FILE *fp;
    const char *scaling;
    int result;

    switch (config->scaling) {
        case TL_SCALE_INTEGER:
            scaling = "integer";
            break;

        case TL_SCALE_ASPECT:
            scaling = "aspect";
            break;

        case TL_SCALE_STRETCH:
            scaling = "stretch";
            break;

        default:
            return -1;
    }

    fp = fopen(path, "w");

    if (!fp) return -1;

    result = fprintf(fp, "[video]\n" "scaling=%s\n", scaling);

    if (fclose(fp) != 0 || result < 0) return -1;

    return 0;
}