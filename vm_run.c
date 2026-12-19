// SPDX-License-Identifier: GPL-2.0-or-later

#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "vm.h"
#include "renderer.h"
#include "end.h"
#include "save.h"
#include "path.h"
#include "log.h"

typedef struct {
    const char *data_dir;
    const char *script_archive;
    const char *start_script;
    const char *soundfont;
    const char *save_path;
    const char *font_dir;
    tl_log_level verbosity;
} tl_options;

static void print_usage(const char *program)
{
    printf(
        "Usage: %s [options]\n"
        "\n"
        "  --data-dir PATH     Game resource directory (default: .)\n"
        "  --language en|de    Game language (default: en)\n"
        "  --script NAME       Starting script (default: MAIN.DAT)\n"
        "  --soundfont PATH    SoundFont file (default: soundfont.sf2)\n"
        "  --save PATH         Override save file location\n"
		"  --font-dir PATH     Font directory (default: fonts)\n"
		"  -q, --quiet        Errors and warnings only\n"
		"  -v                 Enable debug logging\n"
		"  -vv                Enable instruction tracing\n"
		"  --verbose LEVEL    Set verbosity (0-3, default: 1)\n"
        "  --help              Show this help\n",
        program
    );
}

static int parse_options(tl_options *opt,
                         int argc, char **argv)
{
    *opt = (tl_options) {
        .data_dir = ".",
        .script_archive = "DATE",
        .start_script = "MAIN.DAT",
        .soundfont = "soundfont.sf2",
        .save_path = NULL,
        .font_dir = "fonts",
        .verbosity = TL_LOG_INFO,
    };

    for (int i = 1; i < argc; i++) {
        const char *arg = argv[i];

        if (!strcmp(arg, "--help")) {
            print_usage(argv[0]);
            return 1;
        }
        
		if (!strcmp(arg, "-q") || !strcmp(arg, "--quiet")) {
			opt->verbosity = TL_LOG_ERROR;
			continue;
		}

		if (!strcmp(arg, "-v")) {
			if (opt->verbosity < TL_LOG_TRACE)
				opt->verbosity++;
			continue;
		}

		if (!strcmp(arg, "-vv")) {
			opt->verbosity = TL_LOG_TRACE;
			continue;
		}

        if (i + 1 >= argc) {
            fprintf(stderr, "Missing argument: %s\n", arg);
            return -1;
        }

        const char *value = argv[++i];

        if (!strcmp(arg, "--data-dir")) {
            opt->data_dir = value;

        } else if (!strcmp(arg, "--language")) {
            if (!strcmp(value, "en"))
                opt->script_archive = "DATE";
            else if (!strcmp(value, "de"))
                opt->script_archive = "DATG";
            else {
                fprintf(stderr, "Unknown language: %s\n",
                        value);
                return -1;
            }

        } else if (!strcmp(arg, "--script")) {
            opt->start_script = value;

        } else if (!strcmp(arg, "--soundfont")) {
            opt->soundfont = value;

        } else if (!strcmp(arg, "--save")) {
            opt->save_path = value;

        } else if (!strcmp(arg, "--font-dir")) {
			opt->font_dir = value;

		} else if (!strcmp(arg, "--verbose")) {
			if (strlen(value) != 1 ||
				value[0] < '0' || value[0] > '3') {

				fprintf(stderr,
						"Invalid verbosity level: %s (expected 0-3)\n",
						value);
				return -1;
			}

			opt->verbosity = (tl_log_level)(value[0] - '0');
		
		}else {
            fprintf(stderr, "Unknown option: %s\n", arg);
            return -1;
        }
    }

    return 0;
}

int main(int argc, char **argv)
{
    static tl_graphics g;
    static tl_vm v;

    archive scripts = {0}, images = {0};
    tl_renderer renderer = {0};
    mrs_image view = {0};
    tl_font font = {0};
    
    archive effects = {0}, music = {0};
	tl_audio audio = {0};

    uint8_t *data = NULL;
    size_t size, k;

    unsigned steps = 0;
    uint32_t now;

    int ret = 1;
    int running = 1;
    int halted = 0;
    int renderer_ready = 0;

    vm_result r;
    SDL_Event event;

	tl_options opt;

	int options_result = parse_options(&opt, argc, argv);

	if (options_result != 0) return options_result < 0 ? 1 : 0;
		
	log_set_level(opt.verbosity);
	
	SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");

	char scripts_path[TL_PATH_CAPACITY];
	char images_path[TL_PATH_CAPACITY];
	char effects_path[TL_PATH_CAPACITY];
	char music_path[TL_PATH_CAPACITY];
	char end_path[TL_PATH_CAPACITY];
	char save_path[TL_PATH_CAPACITY];

	if (path_join(scripts_path, sizeof scripts_path,
				  opt.data_dir, opt.script_archive) ||
		path_join(images_path, sizeof images_path,
				  opt.data_dir, "MRS") ||
		path_join(effects_path, sizeof effects_path,
				  opt.data_dir, "EFF") ||
		path_join(music_path, sizeof music_path,
				  opt.data_dir, "MIDI") ||
		path_join(end_path, sizeof end_path,
				  opt.data_dir, "END") ||
		path_join(save_path, sizeof save_path,
				  opt.data_dir, "SAVE")) {

		tl_log(TL_LOG_WARNING, "Resource path too long\n");
		return 1;
	}

	if (archive_open(&scripts, scripts_path) != ARCHIVE_OK) {
		tl_log(TL_LOG_WARNING, "Cannot open archive: %s\n",
				scripts_path);
		goto done;
	}

	if (archive_open(&images, images_path) != ARCHIVE_OK) {
		tl_log(TL_LOG_WARNING, "Cannot open archive: %s\n",
				images_path);
		goto done;
	}

	if (archive_read(&scripts, opt.start_script,
					 &data, &size) != ARCHIVE_OK) {
		tl_log(TL_LOG_WARNING, "Cannot load script: %s\n",
				opt.start_script);
		goto done;
	}

	graphics_init(&g);

	if (vm_open(&v, data, size, &g, &images)) {
		tl_log(TL_LOG_WARNING, "DAT open failed\n");
		goto done;
	}
	
	int font_result = font_open_ex(
		&font,
		opt.font_dir,
		16,
		0
	);

	if (font_result != 0) {
		tl_log(TL_LOG_WARNING, "Failed to load font\n");
		goto done;
	}

	if (archive_open(&effects, effects_path) == ARCHIVE_OK) {
		if (audio_open(&audio, &effects) == 0) {
			v.audio = &audio;
			v.settings[14] = 1;
				if (archive_open(&music, music_path) == ARCHIVE_OK &&
					audio_midi_open(&audio, &music, opt.soundfont) == 0) {
					v.settings[7] = 1;
					v.settings[10] = 0;

					tl_log(TL_LOG_INFO, "MIDI initialized successfully\n");
				} else {
					v.settings[10] = 1;

					tl_log(TL_LOG_WARNING, "MIDI unavailable; continuing without music\n");
				}
		}
	}
	
	for (char ch = 'A'; ch <= 'Z'; ch++) {
		tl_log(TL_LOG_DEBUG, "%c: %d pixels\n",
			   ch, font_measure(&font, &ch, 1));
	}

	v.font = &font;

	v.scripts = &scripts;
	v.end_path = end_path;
	v.save_path = opt.save_path ? opt.save_path : save_path;

	if (save_init(v.save_path) != 0) {
		tl_log(TL_LOG_WARNING, "Unable to initialize SAVE: %s\n",
				v.save_path);
		goto done;
	}

	if (end_init(v.end_path) != 0) {
		tl_log(TL_LOG_WARNING, "Unable to initialize END: %s\n", v.end_path);
		goto done;
	}

	/* Record the initial script name without its extension. */
	size_t name_len = strcspn(opt.start_script, ".");

	if (name_len == 0 || name_len > 8) {
		tl_log(TL_LOG_WARNING, "Invalid starting script name\n");
		goto done;
	}

	memcpy(v.primary_script, opt.start_script, name_len);
	v.primary_script[name_len] = '\0';

	if (renderer_open(&renderer) != 0) {
		tl_log(TL_LOG_WARNING, "Renderer open failed: %s\n",
				SDL_GetError());
		goto done;
	}
    renderer_ready = 1;

    while (running) {

        /* Process window and keyboard events. */
        while (SDL_PollEvent(&event)) {
			if (event.type == SDL_MOUSEBUTTONUP && !halted) {
				if (vm_mouse_release(&v,
									 event.button.button,
									 event.button.x,
									 event.button.y) < 0) {
					tl_log(TL_LOG_WARNING, "Invalid input destination\n");
					halted = 1;
				}
			}
			
			if (event.type == SDL_MOUSEMOTION && !halted) {
				vm_mouse_motion(&v, event.motion.x, event.motion.y);
			}
			
			if (event.type == SDL_MOUSEBUTTONDOWN && !halted) {
				vm_mouse_down(&v, event.button.button, event.button.x, event.button.y);
			}
			
            if (event.type == SDL_QUIT) running = 0;

			if (event.type == SDL_KEYDOWN) {
				switch (event.key.keysym.sym) {
					case SDLK_F11:
						if (!event.key.repeat)
							renderer_fullscreen(&renderer);
						break;

					case SDLK_q:
						if (event.key.keysym.mod & KMOD_CTRL)
							running = 0;
						break;

					case SDLK_ESCAPE:
					case SDLK_RETURN:
					case SDLK_KP_ENTER:
					case SDLK_SPACE:
						if (!halted && vm_confirm(&v) < 0) {
							tl_log(TL_LOG_ERROR,
								   "Invalid keyboard input destination\n");
							ret = 1;
							halted = 1;
						}
						break;

					default:
						break;
				}
			}
        }

        if (!running) break;

        now = SDL_GetTicks();

        /* Execute instructions until the VM needs to wait. */
        for (unsigned budget = 0;
             budget < 1000 && !halted;
             budget++) {

            r = vm_step(&v, now);

            if (r == VM_WAIT)
                break;

			if (r == VM_END) {
				tl_log(TL_LOG_DEBUG, "End of script");
				ret = 0;
				running = 0;
				break;
			}

            steps++;

			if (log_enabled(TL_LOG_TRACE)) {
				tl_log(TL_LOG_TRACE,
					   "%06zx +%06zx  %02X %zu",
					   v.last.offset,
					   v.last.offset - v.script.code,
					   v.last.opcode,
					   v.last.length);

				for (k = 0; k < v.last.length; k++)
					tl_log(TL_LOG_TRACE,
						   " %02x", v.last.payload[k]);

				tl_log(TL_LOG_TRACE, "\n");
			}

            if (r != VM_OK) {
                printf("%s%s%s\n",
                       r == VM_UNSUPPORTED
                           ? "Unsupported opcode/subcommand"
                           : "VM error",
                       v.error ? ": " : "",
                       v.error ? v.error : "");

                fflush(stdout);

                ret = r == VM_UNSUPPORTED ? 2 : 1;
                halted = 1;
                break;
            }
        }
        
        if (!running) break;

        /* Update and display the current graphics state. */
        graphics_update(&g, now);
        graphics_view(&g, &view);

        if (renderer_image(&renderer, &view) != 0 ||
            renderer_draw(&renderer) != 0) {
            tl_log(TL_LOG_WARNING, "Rendering failed: %s\n",
                    SDL_GetError());
            ret = 1;
            break;
        }

        SDL_Delay(16);
    }

done:
    if (renderer_ready)
        renderer_close(&renderer);

    vm_close(&v);
    graphics_close(&g);
    free(data);
    archive_close(&scripts);
    archive_close(&images);
    font_close(&font);
    animation_free(&v.animation);
	for (unsigned j = 0; j < TL_TEXT_WINDOWS; j++) {
		free(v.windows[j].saved_background);
		v.windows[j].saved_background = NULL;
		v.windows[j].saved_background_capacity = 0;
		v.windows[j].background_valid = 0;
	}
    
	audio_close(&audio);
	archive_close(&effects);
	archive_close(&music);

    return ret;
}