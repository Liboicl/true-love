// SPDX-License-Identifier: GPL-2.0-or-later

#ifndef TL_VM_H
#define TL_VM_H
#include "dat.h"
#include "graphics.h"
#include "archive.h"
#include "animation.h"
#include "text_table.h"
#include "font.h"
#include "audio.h"

#define TL_SCRIPT_CAPACITY 65536

typedef enum { VM_OK, VM_END, VM_UNSUPPORTED, VM_ERROR, VM_WAIT } vm_result;

typedef enum {
    TL_NAV_UP,
    TL_NAV_DOWN,
    TL_NAV_LEFT,
    TL_NAV_RIGHT
} tl_direction;

#define TL_TEXT_WINDOWS 5
#define TL_RETURN_STACK_CAPACITY 1024
#define TL_SETTINGS_COUNT 16

typedef struct {
    uint8_t background;
    uint8_t foreground;
    uint8_t fill_override;
    uint8_t immediate_text;

    int enabled;
    int visible;
    int state;

    int x, y;
    int width, height;

    int text_left, text_top;
    int text_right, text_bottom;

    int cursor_x, cursor_y;
    int reset_x;
    
    int marker_x, marker_y;
	int marker_parameter;

	uint8_t *saved_background;
	size_t saved_background_capacity;

	int saved_x;
	int saved_y;
	int saved_width;
	int saved_height;
	int background_valid;
} tl_window_style;

typedef struct {
    int left;
    int top;
    int right;
    int bottom;

    uint16_t destination_label;
    uint8_t condition_type;
    uint16_t condition_index;
} tl_menu_entry;

#define TL_MENU_HISTORY_SIZE 32

typedef struct {
    char script[9];
    uint64_t layout;
    uint16_t selected;
    int valid;
} tl_menu_history_entry;

typedef struct {
	tl_dat script; 
	tl_graphics *graphics; 
	archive *images; 
	tl_instruction last; 
	const char *error;
	const char *end_path;
	const char *save_path;
	
	uint8_t endings[256];
	uint16_t variables[256];
	uint8_t flags[256];
	uint8_t flags2[256];
	uint8_t byte_variables[256];
	
	archive *scripts;
	tl_text_table names;
	
	uint8_t font_flags;
	
	tl_window_style windows[TL_TEXT_WINDOWS];
	size_t return_stack[TL_RETURN_STACK_CAPACITY];
	size_t return_depth;
	int midi_playing;
	uint8_t settings[TL_SETTINGS_COUNT];
	
	uint32_t wait_start;
	uint32_t wait_duration;
	int wait_blocking;
	
	unsigned current_window;
	
	mrs_image window_skin[2];
	unsigned window_skin_slot;
	mrs_image auxiliary_skin;
	mrs_image click_marker;
	
	uint8_t script_buffer[TL_SCRIPT_CAPACITY];

	char primary_script[9];
	char secondary_script[9];

	int script_context;
	size_t continuation_pc;
	
	int input_waiting;
	uint16_t input_left_label;
	uint16_t input_right_label;

	int mouse_x;
	int mouse_y;
	int mouse_offset_x;
	int mouse_offset_y;
	
	uint8_t auxiliary_mode;
	uint8_t auxiliary_foreground;
	int auxiliary_enabled;

	uint8_t auxiliary_return_mode;
	uint8_t auxiliary_result_word;
	uint8_t auxiliary_result_byte;

	uint16_t input_bounds[4];
	
	tl_menu_entry menu_entries[256];

	unsigned menu_count;
	uint16_t menu_table_label;
	uint16_t menu_selected;
	uint16_t menu_pressed;

	int menu_active;
	int menu_mouse_down;
	
	int mouse_left_down;
	int mouse_right_down;
	int confirm_down;
	int cancel_down;

	uint16_t menu_left_label;
	uint16_t menu_right_label;
	
	tl_menu_history_entry menu_history[TL_MENU_HISTORY_SIZE];
	unsigned menu_history_next;

	int menu_polling;
	int menu_poll_button;
	int menu_move_pending;
	int menu_move_x;
	int menu_move_y;

	tl_font *font;
	
	tl_animation animation;
	
	tl_audio *audio;

	size_t primary_checkpoint;
	size_t secondary_checkpoint;
	
	uint8_t condition_tables[64][64];

	int pointer_input;
} tl_vm;

int vm_mouse_release(tl_vm *v, int button, int x, int y);
void vm_mouse_motion(tl_vm *v, int x, int y);
void vm_mouse_down(tl_vm *v, int button, int x, int y);
int vm_open(tl_vm *v,const uint8_t *data,size_t size,tl_graphics *g,archive *images);
void vm_close(tl_vm *v);
vm_result vm_step(tl_vm *v,uint32_t now);

int vm_confirm(tl_vm *v);
int vm_cancel(tl_vm *v);
void vm_navigate(tl_vm *v, tl_direction direction);
#endif
