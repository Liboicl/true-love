#include "vm.h"
#include "renderer.h"
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

    if (argc != 4) {
        fprintf(stderr, "usage: %s DATE MRS TITLE.DAT\n",
                argv[0]);
        return 1;
    }

    if (archive_open(&scripts, argv[1]) ||
        archive_open(&images, argv[2]) ||
        archive_read(&scripts, argv[3], &data, &size)) {
        fprintf(stderr, "archive/resource open failed\n");
        goto done;
    }

	graphics_init(&g);

	if (vm_open(&v, data, size, &g, &images)) {
		fprintf(stderr, "DAT open failed\n");
		goto done;
	}
	
	char *base_path = SDL_GetBasePath();

	int font_result = font_open_ex(
		&font,
		base_path ? base_path : ".",
		16,
		0 // 1 for native font matching versus classic Window 98 behavior
	);

	SDL_free(base_path);

	if (font_result != 0) {
		fprintf(stderr, "Failed to load font\n");
		goto done;
	}

	if (archive_open(&effects, "truelove/EFF") == ARCHIVE_OK) {
		if (audio_open(&audio, &effects) == 0) {
			v.audio = &audio;
			v.settings[14] = 1;
				if (archive_open(&music, "truelove/MIDI") == ARCHIVE_OK &&
					audio_midi_open(&audio, &music, "soundfont.sf2") == 0) {
					v.settings[7] = 1;
					v.settings[10] = 0;

					fprintf(stderr, "MIDI initialized successfully\n");
				} else {
					v.settings[10] = 1;

					fprintf(stderr, "MIDI unavailable; continuing without music\n");
				}
		}
	}
	
	for (char ch = 'A'; ch <= 'Z'; ch++) {
		printf("%c: %d pixels\n",
			   ch, font_measure(&font, &ch, 1));
	}

	v.font = &font;

	v.scripts = &scripts;
	v.end_path = "truelove/END";
	v.save_path = "SAVE.test";

	/* Record the initial script name without its extension. */
	size_t name_len = strcspn(argv[3], ".");

	if (name_len <= 8) {
		memcpy(v.primary_script, argv[3], name_len);
		v.primary_script[name_len] = '\0';
	}

	if (renderer_open(&renderer) != 0) {
		fprintf(stderr, "Renderer open failed: %s\n",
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
					fprintf(stderr, "Invalid input destination\n");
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
                if (event.key.keysym.sym == SDLK_ESCAPE) running = 0;

                if (event.key.keysym.sym == SDLK_F11) renderer_fullscreen(&renderer);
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
				puts("End of script");
				ret = 0;
				running = 0;
				break;
			}

            steps++;

            printf("%06zx +%06zx  %02X %zu",
                   v.last.offset,
                   v.last.offset - v.script.code,
                   v.last.opcode,
                   v.last.length);

            for (k = 0; k < v.last.length; k++)
                printf(" %02x", v.last.payload[k]);

            puts("");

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
            fprintf(stderr, "Rendering failed: %s\n",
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