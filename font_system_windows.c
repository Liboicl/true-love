// SPDX-License-Identifier: GPL-2.0-or-later

#include <string.h>
#include <windows.h>

#include "font_system.h"
#include "path.h"
#include "log.h"

static const char *const fonts_classic[][6] = {
    [TL_FONT_INITIAL] = {
        "serife.fon", "seriff.fon", "times.ttf",
        "georgia.ttf", NULL
    },
    [TL_FONT_NORMAL] = {
        "coure.fon", "courf.fon", "cour.ttf",
        "consola.ttf", NULL
    },
    [TL_FONT_BOLD] = {
        "courbd.ttf", "consolab.ttf", NULL
    }
};

static const char *const fonts_native[][6] = {
    [TL_FONT_INITIAL] = {
        "times.ttf", "georgia.ttf", NULL
    },
    [TL_FONT_NORMAL] = {
        "consola.ttf", "cour.ttf", NULL
    },
    [TL_FONT_BOLD] = {
        "consolab.ttf", "courbd.ttf", NULL
    }
};

static const char *const registry_classic[][8] = {
    [TL_FONT_INITIAL] = {
        "MS Serif",
        "Times New Roman (TrueType)",
        "Liberation Serif (TrueType)",
        "Noto Serif Regular (TrueType)",
        "Source Serif Pro (TrueType)",
        NULL
    },
    [TL_FONT_NORMAL] = {
        "Courier",
        "Courier New (TrueType)",
        "Liberation Mono (TrueType)",
        "DejaVu Sans Mono (TrueType)",
        "Source Code Pro (TrueType)",
        NULL
    },
    [TL_FONT_BOLD] = {
        "Courier New Bold (TrueType)",
        "Liberation Mono Bold (TrueType)",
        "DejaVu Sans Mono Bold (TrueType)",
        "Source Code Pro Bold (TrueType)",
        NULL
    }
};

static const char *const registry_native[][8] = {
    [TL_FONT_INITIAL] = {
        "Georgia (TrueType)",
        "Times New Roman (TrueType)",
        "Noto Serif Regular (TrueType)",
        "Source Serif Pro (TrueType)",
        NULL
    },
    [TL_FONT_NORMAL] = {
        "Consolas (TrueType)",
        "DejaVu Sans Mono (TrueType)",
        "Source Code Pro (TrueType)",
        "Courier New (TrueType)",
        "Liberation Mono (TrueType)",
        NULL
    },
    [TL_FONT_BOLD] = {
        "Consolas Bold (TrueType)",
        "DejaVu Sans Mono Bold (TrueType)",
        "Source Code Pro Bold (TrueType)",
        "Courier New Bold (TrueType)",
        "Liberation Mono Bold (TrueType)",
        NULL
    }
};

static int font_try_file(tl_font *f,
                         const char *path,
                         FT_Face *face)
{
    if (FT_New_Face(f->library, path, 0, face))
        return -1;

    tl_log(TL_LOG_INFO,
           "[FONT] System font: %s\n", path);

    return 0;
}

static int font_open_registry(tl_font *f,
                              tl_font_mode mode,
                              const char *directory,
                              FT_Face *face)
{
    HKEY key;

    if (RegOpenKeyExA(
            HKEY_LOCAL_MACHINE,
            "SOFTWARE\\Microsoft\\Windows NT\\"
            "CurrentVersion\\Fonts",
            0, KEY_READ, &key) != ERROR_SUCCESS)
        return -1;

    const char *const *names = f->native
        ? registry_native[mode]
        : registry_classic[mode];

    char value[TL_PATH_CAPACITY];
    char path[TL_PATH_CAPACITY];

    int result = -1;

    for (size_t i = 0; names[i]; i++) {
        DWORD size = sizeof(value);
        DWORD type;

        if (RegQueryValueExA(
                key, names[i], NULL, &type,
                (LPBYTE)value, &size) != ERROR_SUCCESS) continue;

        if (type != REG_SZ || !size) continue;

        value[sizeof(value) - 1] = '\0';

        /* Absolute path, including Wine's Z: drive. */
        if ((value[0] && value[1] == ':') ||
            value[0] == '\\' || value[0] == '/') {

            if (!font_try_file(f, value, face)) {
                result = 0;
                break;
            }

        } else {
            /* Relative to the Windows Fonts directory. */
            if (path_join(path, sizeof(path), directory, value)) continue;

            if (!font_try_file(f, path, face)) {
                result = 0;
                break;
            }
        }
    }

    RegCloseKey(key);

    return result;
}

int font_open_system(tl_font *f,
                     tl_font_mode mode,
                     FT_Face *face)
{
    if ((unsigned)mode >= TL_FONT_COUNT) return -1;

    char windows[TL_PATH_CAPACITY];
    char directory[TL_PATH_CAPACITY];
    char path[TL_PATH_CAPACITY];

    UINT length = GetWindowsDirectoryA(windows, sizeof(windows));

    if (!length || length >= sizeof(windows)) return -1;

    if (path_join(directory, sizeof(directory), windows, "Fonts")) return -1;

    const char *const *names = f->native
        ? fonts_native[mode]
        : fonts_classic[mode];

    /* Try standard Windows font files first. */
    for (size_t i = 0; names[i]; i++) {
        if (path_join(path, sizeof(path), directory, names[i])) continue;

        if (!font_try_file(f, path, face)) return 0;
    }

    /* Fall back to registered system fonts. */
    if (!font_open_registry(f, mode, directory, face)) return 0;

    tl_log(TL_LOG_INFO, "[FONT] No usable system font for mode %d\n", (int)mode);

    return -1;
}