// SPDX-License-Identifier: GPL-2.0-or-later

#include <stdlib.h>
#include <string.h>
#include <stdio.h>

#include "vm.h"
#include "save.h"
#include "log.h"

static void vm_menu_highlight(tl_vm *v, unsigned index);

static unsigned be(const uint8_t *p){
	return ((unsigned)p[0]<<8)|p[1];
}

int vm_open(tl_vm *v,const uint8_t *data,size_t size,tl_graphics *g,archive *images){
	memset(v,0,sizeof *v);
	
	for (int j = 0; j < TL_TEXT_WINDOWS; j++){
		v->windows[j].foreground = 255;
		v->windows[j].enabled = 1;
	}
	
	v->settings[6] = 1;
	v->settings[15] = 10;

	/* Audio backends are not implemented yet. */
	v->settings[4] = 0;
	v->settings[14] = 0;

	v->settings[7] = 0;
	v->settings[10] = 1;
	
	v->graphics=g;
	v->images=images;
	
	v->auxiliary_enabled = 1;
	
	if (!g || !images || !data || size > TL_SCRIPT_CAPACITY) return -1;

	memcpy(v->script_buffer, data, size);

	return dat_open(&v->script,
					v->script_buffer, size) == DAT_OK ? 0 : -1;
}

void vm_close(tl_vm *v)
{
    if (!v)
        return;

    text_table_free(&v->names);

    mrs_free(&v->window_skin[0]);
    mrs_free(&v->window_skin[1]);
    mrs_free(&v->auxiliary_skin);
    mrs_free(&v->click_marker);
}

static int vm_load_end(tl_vm *v){
    uint8_t buf[256];
    FILE *f;
    size_t n;

    if(!v->end_path)
        return 0;

    f=fopen(v->end_path,"rb");
    if(!f)
        return -1;

    n=fread(buf,1,sizeof buf,f);
    fclose(f);

    if(n!=sizeof buf)
        return -1;

    memcpy(v->endings,buf,sizeof buf);
    return 0;
}

static int vm_resolve(tl_vm *v, uint16_t *value){
    unsigned index;

    if(*value & 0x8000){
        index = *value & 0x7fff;

        if(index >= 256)
            return -1;

        *value = v->variables[index];
    }

    return 0;
}

static int vm_resolve_extended(tl_vm *v, uint16_t *value){
    if((*value & 0xc000) == 0xc000){
        unsigned limit = *value & 0x3fff;

        if(!limit)
            return -1;

        *value = (uint16_t)(rand() % limit);
        return 0;
    }

    return vm_resolve(v, value);
}

static int vm_change_script(tl_vm *v, const char *name)
{
    char filename[13];
    uint8_t *data = NULL;
    size_t size = 0;
    size_t len = strlen(name);
    tl_dat parsed;

	v->menu_polling = 0;
	v->menu_poll_button = 0;

    if (!v->scripts || len == 0 || len > 8) return -1;

    snprintf(filename, sizeof filename, "%s.DAT", name);

    if (archive_read(v->scripts, filename,
                     &data, &size) != ARCHIVE_OK) return -1;

    if (size > TL_SCRIPT_CAPACITY ||
        dat_open(&parsed, data, size) != DAT_OK) {
        free(data);
        return -1;
    }

    memcpy(v->script_buffer, data, size);
    free(data);

    parsed.data = v->script_buffer;
    v->script = parsed;

    char *destination = v->script_context
                      ? v->secondary_script
                      : v->primary_script;

    memset(destination, 0, 9);
    memcpy(destination, name, len);

    return 0;
}

static int vm_validate_checkpoint(const tl_dat *d,
                                  size_t checkpoint)
{
    tl_dat scan;
    tl_instruction i;

    /* Zero indicates no checkpoint. */
    if (checkpoint == 0) return 0;

    if (dat_validate_offset(d, checkpoint) != DAT_OK) return -1;

    scan = *d;

    if (dat_seek(&scan, checkpoint) != DAT_OK) return -1;

    if (dat_next(&scan, &i) != DAT_OK) return -1;

    if (i.opcode != 0x14 || i.length != 0) return -1;

    return 0;
}

static int vm_menu_activate(tl_vm *v, uint16_t label)
{
    size_t target;

    if (dat_label(&v->script, label, &target) != DAT_OK) return -1;

    if (dat_seek(&v->script, target) != DAT_OK) return -1;

    vm_menu_highlight(v, v->menu_selected);

    v->menu_selected = 0xffff;
    v->menu_pressed = 0xffff;
    v->menu_mouse_down = 0;
    v->menu_active = 0;

    return 1;
}

static int vm_menu_release(tl_vm *v, int button, int x, int y)
{
    uint16_t label;

    v->menu_move_pending = 0;

    if (button == 1) {
        if (!v->menu_mouse_down) return 0;

        vm_mouse_motion(v, x, y);

        if (v->menu_selected == 0xffff) {
            label = v->menu_left_label;
        } else {
            label = v->menu_entries[
                v->menu_selected
            ].destination_label;
        }

    } else if (button == 3) {
        label = v->menu_right_label;
    } else {
        return 0;
    }

    return vm_menu_activate(v, label);
}

static int vm_input_release(tl_vm *v, int button)
{
    uint16_t label;
    size_t offset;

    if (!v->input_waiting) return 0;

    switch (button) {
        case 1:
            label = v->input_left_label;
            break;

        case 3:
            label = v->input_right_label;
            break;

        default:
			return 0;
    }

    if (dat_label(&v->script, label, &offset) != DAT_OK) return -1;

    if (dat_seek(&v->script, offset) != DAT_OK) return -1;

    v->input_waiting = 0;

    return 1;
}

int vm_mouse_release(tl_vm *v, int button, int x, int y)
{
	v->menu_move_pending = 0;
	v->pointer_input = 1;

    tl_log(TL_LOG_DEBUG,
           "Mouse release: button=%d x=%d y=%d menu=%d input=%d\n",
           button, x, y,
           v->menu_active,
           v->input_waiting);

    v->mouse_x = x;
    v->mouse_y = y;

    if (button == 1) v->mouse_left_down = 0;

    if (button == 3) v->mouse_right_down = 0;

    if (v->menu_active) return vm_menu_release(v, button, x, y);

    return vm_input_release(v, button);
}

static void vm_menu_parse(tl_menu_entry *entry,
                          const uint8_t *p)
{
    entry->left = be(p);
    entry->top = be(p + 2);
    entry->right = be(p + 4);
    entry->bottom = be(p + 6);

    entry->destination_label = be(p + 8);
    entry->condition_type = p[10];
    entry->condition_index = be(p + 11);
}

static int vm_menu_enabled(const tl_vm *v,
                           const tl_menu_entry *entry){
    unsigned index = entry->condition_index;

    switch (entry->condition_type) {
		case 0:
			return index < 2048 &&
				(v->flags[index >> 3] &
				 (1u << (index & 7))) != 0;

		case 1:
			return index < 2048 &&
				(v->flags2[index >> 3] &
				 (1u << (index & 7))) != 0;

		case 2:
			return index < 256 &&
				v->byte_variables[index] != 0;

		case 3:
			return index < 256 &&
				v->variables[index] != 0;

		default:
			return 0;
    }
}

static int vm_menu_load(tl_vm *v,
                        uint16_t label,
                        unsigned count){
    tl_dat d = v->script;
    tl_instruction i;
    size_t target;
    unsigned j;

    if (count > 255) return -1;

    if (dat_label(&d, label, &target) != DAT_OK) return -1;

    if (dat_seek(&d, target) != DAT_OK) return -1;

    for (j = 0; j < count; j++) {
        if (dat_next(&d, &i) != DAT_OK) return -1;

        if (i.opcode != 0xae || i.length != 13) return -1;

        vm_menu_parse(&v->menu_entries[j],
                      i.payload);
    }

    v->menu_count = count;
	v->menu_table_label = label;
    v->menu_selected = 0xffff;
    v->menu_pressed = 0xffff;
    v->menu_mouse_down = 0;

    return 0;
}

static int vm_menu_entry_hit(const tl_vm *v,
                             int x, int y,
                             unsigned index){
    const tl_menu_entry *entry;

    if (index >= v->menu_count) return 0;

    entry = &v->menu_entries[index];

    return x >= entry->left &&
           x < entry->right &&
           y >= entry->top &&
           y < entry->bottom &&
           vm_menu_enabled(v, entry);
}

static uint16_t vm_menu_hit_test(const tl_vm *v,
                                 int x, int y){
    unsigned i;

    for (i = 0; i < v->menu_count; i++) {
        if (vm_menu_entry_hit(v, x, y, i)) return (uint16_t)i;
    }

    return 0xffff;
}

static void vm_menu_highlight(tl_vm *v,
                              unsigned index){
    const tl_menu_entry *e;

    if (index >= v->menu_count) return;

    e = &v->menu_entries[index];

    graphics_xor_rect(v->graphics, 0,
                      e->left, e->top,
                      e->right - e->left,
                      e->bottom - e->top,
                      0x0f);
}

static uint16_t vm_menu_first_enabled(const tl_vm *v)
{
    for (unsigned i = 0; i < v->menu_count; i++) {
        if (vm_menu_enabled(v, &v->menu_entries[i])) return i;
    }

    return 0xffff;
}

static const char *vm_menu_script(const tl_vm *v)
{
    return v->script_context ? v->secondary_script : v->primary_script;
}

static uint64_t vm_menu_layout(const tl_vm *v)
{
    uint64_t hash = UINT64_C(14695981039346656037);

    hash ^= v->menu_table_label;
    hash *= UINT64_C(1099511628211);

    hash ^= v->menu_count;
    hash *= UINT64_C(1099511628211);

    hash ^= v->auxiliary_mode;
    hash *= UINT64_C(1099511628211);

    for (unsigned i = 0; i < v->menu_count; i++) {
        const tl_menu_entry *e = &v->menu_entries[i];

        const int bounds[] = {
            e->left,
            e->top,
            e->right,
            e->bottom
        };

        for (unsigned j = 0; j < 4; j++) {
            hash ^= (uint32_t)bounds[j];
            hash *= UINT64_C(1099511628211);
        }
    }

    return hash;
}

static void vm_menu_remember(tl_vm *v)
{
    if (v->pointer_input ||
        v->menu_selected >= v->menu_count ||
        !vm_menu_enabled(v,
            &v->menu_entries[v->menu_selected]))
        return;

    uint64_t layout = vm_menu_layout(v);
    const char *script = vm_menu_script(v);

    tl_menu_history_entry *entry = NULL;

    for (unsigned i = 0; i < TL_MENU_HISTORY_SIZE; i++) {
        tl_menu_history_entry *e = &v->menu_history[i];

        if (e->valid &&
            e->layout == layout &&
            strcmp(e->script, script) == 0) {
            entry = e;
            break;
        }
    }

    if (!entry) {
        entry = &v->menu_history[v->menu_history_next];

        v->menu_history_next =
            (v->menu_history_next + 1) %
            TL_MENU_HISTORY_SIZE;
    }

    memcpy(entry->script, script, sizeof entry->script);

    entry->layout = layout;
    entry->selected = v->menu_selected;
    entry->valid = 1;
}

static uint16_t vm_menu_restore(const tl_vm *v)
{
    uint64_t layout = vm_menu_layout(v);
    const char *script = vm_menu_script(v);

    for (unsigned i = 0; i < TL_MENU_HISTORY_SIZE; i++) {
        const tl_menu_history_entry *e =
            &v->menu_history[i];

        if (e->valid &&
            e->layout == layout &&
            strcmp(e->script, script) == 0 &&
            e->selected < v->menu_count &&
            vm_menu_enabled(v, &v->menu_entries[e->selected])) {

            return e->selected;
        }
    }

    return vm_menu_first_enabled(v);
}

void vm_navigate(tl_vm *v, tl_direction direction)
{
    unsigned best = 0xffff;
    int64_t best_score = INT64_MAX;

	int was_pointer = v->pointer_input;
	v->pointer_input = 0;

	if ((!v->menu_active && !v->menu_polling) || v->menu_mouse_down) return;

    unsigned current = v->menu_selected;

	if (was_pointer) {
		unsigned restored = vm_menu_restore(v);

		if (restored < v->menu_count) {
			if (v->menu_active) {
				vm_menu_highlight(v, current);
				vm_menu_highlight(v, restored);
			}

			v->menu_selected = restored;
			current = restored;
		}
	}

    /* Select the first enabled entry if none is selected. */
	if (current >= v->menu_count ||
		!vm_menu_enabled(v, &v->menu_entries[current])) {

		best = vm_menu_first_enabled(v);

	} else {
        const tl_menu_entry *origin = &v->menu_entries[current];

        int cx = (origin->left + origin->right) / 2;
        int cy = (origin->top + origin->bottom) / 2;

        for (unsigned i = 0; i < v->menu_count; i++) {
            const tl_menu_entry *e = &v->menu_entries[i];

            if (i == current || !vm_menu_enabled(v, e)) continue;

            int x = (e->left + e->right) / 2;
            int y = (e->top + e->bottom) / 2;

            int dx = x - cx;
            int dy = y - cy;

            int forward;
            int sideways;

            switch (direction) {
                case TL_NAV_UP:
                    forward = -dy;
                    sideways = dx;
                    break;

                case TL_NAV_DOWN:
                    forward = dy;
                    sideways = dx;
                    break;

                case TL_NAV_LEFT:
                    forward = -dx;
                    sideways = dy;
                    break;

                case TL_NAV_RIGHT:
                    forward = dx;
                    sideways = dy;
                    break;

                default:
                    return;
            }

            if (forward <= 0) continue;

            int64_t score =
                (int64_t)forward * forward +
                (int64_t)sideways * sideways * 4;

            if (score < best_score) {
                best_score = score;
                best = i;
            }
        }
    }

	if (best == 0xffff || best == current) {
		if (!was_pointer || !v->menu_polling || current >= v->menu_count) return;

		best = current;
	}

	if (v->menu_polling) {
		const tl_menu_entry *e = &v->menu_entries[best];

		v->menu_selected = best;
		vm_menu_remember(v);

		/* Queue the destination. */
		v->menu_move_x = (e->left + e->right) / 2;
		v->menu_move_y = (e->top + e->bottom) / 2;
		v->menu_move_pending = 1;

		/* Leave the current selectable region first. */
		v->mouse_x = 0;
		v->mouse_y = 0;

		return;
	}

	vm_menu_highlight(v, current);

	v->menu_selected = best;

	vm_menu_highlight(v, best);
	vm_menu_remember(v);
}

int vm_confirm(tl_vm *v)
{
    v->pointer_input = 0;

    if (v->menu_polling && !v->menu_active) {
        v->menu_poll_button = 1;
        return 1;
    }

    if (v->menu_active) {
        if (v->menu_mouse_down) return 0;

        if (v->menu_selected >= v->menu_count ||
            !vm_menu_enabled(
                v, &v->menu_entries[v->menu_selected])) {

            vm_navigate(v, TL_NAV_DOWN);
            return 0;
        }

        vm_menu_remember(v);

        return vm_menu_activate(
            v,
            v->menu_entries[
                v->menu_selected
            ].destination_label
        );
    }

    return vm_input_release(v, 1);
}

int vm_cancel(tl_vm *v)
{
    v->pointer_input = 0;

    if (v->menu_polling && !v->menu_active) {
        v->menu_poll_button = 3;
        return 1;
    }

    if (v->menu_active) {
        vm_menu_remember(v);
        return vm_menu_activate(v, v->menu_right_label);
    }

    return vm_input_release(v, 3);
}

void vm_mouse_motion(tl_vm *v, int x, int y){
    uint16_t selected = 0xffff;

    v->mouse_x = x;
    v->mouse_y = y;
    v->pointer_input = 1;

    if (!v->menu_active) return;

    if (v->menu_mouse_down) {
        if (vm_menu_entry_hit(v, x, y,
                              v->menu_pressed)) selected = v->menu_pressed;
    } else {
        selected = vm_menu_hit_test(v, x, y);
    }

    if (selected == v->menu_selected) return;

    vm_menu_highlight(v, v->menu_selected);

    v->menu_selected = selected;

    vm_menu_highlight(v, v->menu_selected);
}

void vm_mouse_down(tl_vm *v, int button, int x, int y)
{
	v->menu_move_pending = 0;
    v->mouse_x = x;
    v->mouse_y = y;
    v->pointer_input = 1;

    if (button == 1)
        v->mouse_left_down = 1;

    if (button == 3)
        v->mouse_right_down = 1;

    if (!v->menu_active || button != 1)
        return;

    v->menu_pressed = vm_menu_hit_test(v, x, y);
    v->menu_mouse_down = 1;
}

static void vm_window_tile(
    tl_canvas *canvas,
    const mrs_image *skin,
    int sx, int sy,
    int dx, int dy,
    int width, int height)
{
    for (int y = 0; y < height; y++) {
        if (dy + y < 0 || dy + y >= TL_HEIGHT) continue;

        for (int x = 0; x < width; x++) {
            if (dx + x < 0 || dx + x >= TL_WIDTH) continue;

            size_t src =
                (size_t)(sy + y) * skin->width +
                sx + x;

            size_t dst =
                (size_t)(dy + y) * TL_WIDTH +
                dx + x;

            uint8_t image = skin->pixels[src];
            uint8_t mask = skin->pixels[src + 48];

            canvas->pixels[dst] = (canvas->pixels[dst] & mask) | image;
        }
    }
}

static int vm_window_capture(tl_vm *v, tl_window_style *w)
{
    if (!w->enabled || w->visible) return 0;

    if (w->width <= 0 || w->height <= 0) return -1;

    if (w->x < 0 || w->y < 0 ||
        w->width > TL_WIDTH ||
        w->height > TL_HEIGHT ||
        w->x > TL_WIDTH - w->width ||
        w->y > TL_HEIGHT - w->height) return -1;

    size_t size = (size_t)w->width * w->height;

    if (size > w->saved_background_capacity) {
        uint8_t *buffer = realloc(
            w->saved_background, size
        );

        if (!buffer) return -1;

        w->saved_background = buffer;
        w->saved_background_capacity = size;
    }

    tl_canvas *canvas = &v->graphics->surface[0];

    for (int y = 0; y < w->height; y++) {
        memcpy(
            w->saved_background + (size_t)y * w->width,
            canvas->pixels +
                (w->y + y) * TL_WIDTH + w->x,
            w->width
        );
    }

    w->saved_x = w->x;
    w->saved_y = w->y;
    w->saved_width = w->width;
    w->saved_height = w->height;
    w->background_valid = 1;

    return 1;
}

static int vm_window_open(tl_vm *v, tl_window_style *w)
{
	if (!w->enabled) return 0;

	if (w->visible)
		return 0;

    unsigned slot = v->window_skin_slot;

    if (slot >= 2) return -1;

    const mrs_image *skin = &v->window_skin[slot];

    /* Original engine skips opening without a skin. */
	if (!skin->pixels) return 0;

    int tile_width = 16;
    int tile_height = slot ? 16 : 20;
    int border_height = slot ? 16 : 10;

    if (skin->width != 96 ||
        skin->height < tile_height + border_height * 2) return -1;

    if (w->width < tile_width * 2 ||
        w->height < border_height * 2) return -1;

    int rc = vm_window_capture(v, w);

    if (rc <= 0) return rc;

    tl_canvas *canvas = &v->graphics->surface[0];

    int left = w->x;
    int top = w->y;
    int right = w->x + w->width - tile_width;
    int bottom = w->y + w->height - border_height;

    int middle_y = border_height;
    int bottom_y = border_height + tile_height;

    w->visible = 1;
    tl_log(TL_LOG_DEBUG,"WINDOW: opened slot=%u x=%d y=%d w=%d h=%d\n",
       slot, w->x, w->y, w->width, w->height);

    /* Interior tiles. */
    for (int y = top + border_height;
         y < bottom;
         y += tile_height) {

        int h = bottom - y;

        if (h > tile_height)
            h = tile_height;

        for (int x = left + tile_width;
             x < right;
             x += tile_width) {

            int width = right - x;

            if (width > tile_width)
                width = tile_width;

            vm_window_tile(
                canvas, skin,
                16, middle_y,
                x, y,
                width, h
            );
        }
    }

    /* Left and right edges. */
    for (int y = top + border_height;
         y < bottom;
         y += tile_height) {

        int h = bottom - y;

        if (h > tile_height)
            h = tile_height;

        vm_window_tile(
            canvas, skin,
            0, middle_y,
            left, y,
            tile_width, h
        );

        vm_window_tile(
            canvas, skin,
            32, middle_y,
            right, y,
            tile_width, h
        );
    }

    /* Top and bottom edges. */
    for (int x = left + tile_width;
         x < right;
         x += tile_width) {

        int width = right - x;

        if (width > tile_width)
            width = tile_width;

        vm_window_tile(
            canvas, skin,
            16, 0,
            x, top,
            width, border_height
        );

        vm_window_tile(
            canvas, skin,
            16, bottom_y,
            x, bottom,
            width, border_height
        );
    }

    /* Four corners. */
    vm_window_tile(
        canvas, skin,
        0, 0,
        left, top,
        tile_width, border_height
    );

    vm_window_tile(
        canvas, skin,
        32, 0,
        right, top,
        tile_width, border_height
    );

    vm_window_tile(
        canvas, skin,
        0, bottom_y,
        left, bottom,
        tile_width, border_height
    );

    vm_window_tile(
        canvas, skin,
        32, bottom_y,
        right, bottom,
        tile_width, border_height
    );

    return 1;
}

static void vm_window_restore(tl_vm *v, tl_window_style *w)
{
    if (!w->enabled || !w->visible ||
        !w->background_valid) return;

        tl_log(TL_LOG_DEBUG,"WINDOW: restoring x=%d y=%d w=%d h=%d\n",
       w->saved_x, w->saved_y,
       w->saved_width, w->saved_height);

    tl_canvas *canvas = &v->graphics->surface[0];

    for (int y = 0; y < w->saved_height; y++) {
        memcpy(
            canvas->pixels +
                (w->saved_y + y) * TL_WIDTH +
                w->saved_x,
            w->saved_background +
                (size_t)y * w->saved_width,
            w->saved_width
        );
    }

    w->visible = 0;
    w->background_valid = 0;
}

static void vm_window_close(tl_vm *v, tl_window_style *w)
{
    if (w->state == 3 || w->state == 4) {
        w->visible = 0;
        w->state = 0;
        w->background_valid = 0;
        return;
    }

    vm_window_restore(v, w);
}

vm_result vm_step(tl_vm *v,uint32_t now){
	tl_instruction *i=&v->last;
	const uint8_t *p;
	size_t n;
	tl_graphics *g=v->graphics;
	dat_result r;
	
	graphics_update(g, now);
	graphics_dissolve_update(g, now);
	animation_update(&v->animation,
                 &g->surface[0], now);

	if (g->fading || g->dissolve.active) return VM_WAIT;

	if (v->wait_duration) {
		if ((uint32_t)(now - v->wait_start) >= v->wait_duration) {
			v->wait_duration = 0;
			v->wait_blocking = 0;
		} else if (v->wait_blocking) {
			return VM_WAIT;
		}
	}
	 
	if (v->input_waiting) return VM_WAIT;
	
	if (v->menu_active) return VM_WAIT;
	
	if (graphics_transition_update(v->graphics, now) != 0) {
		v->error = "Graphics transition failed";
		return VM_ERROR;
	}

	if (v->graphics->transition.active) return VM_WAIT;
		
	r=dat_next(&v->script,i);
	if(r==DAT_END){
		return VM_END;
	}
 
	if(r!=DAT_OK){
		v->error="invalid instruction";
		return VM_ERROR;
	}
	
	p=i->payload;
	n=i->length;
	v->error=NULL;
 
	switch(i->opcode){
		case 0x14:
			if (n != 0) goto malformed;

			if (v->script_context){
				v->secondary_checkpoint = i->offset;
			}else{
				v->primary_checkpoint = i->offset;
			}

			break;
		case 0x17:
			if (n != 1) goto malformed;

			v->auxiliary_mode = (p[0] == 1) ? 3 : p[0];
			v->auxiliary_enabled = (v->auxiliary_mode == 0);

			break;

		case 0x19:{
			const uint8_t *z;
			char name[13];
			size_t len, sz;
			uint8_t *data;
			unsigned stride;
			text_table_result rc;

			if(n < 3) goto malformed;

			stride = p[0];

			z = memchr(p + 1, 0, n - 1);
			if(!z) goto malformed;

			len = (size_t)(z - (p + 1));

			if(!len || len > 8 || stride < 2) goto malformed;

			memcpy(name, p + 1, len);
			memcpy(name + len, ".DAT", 5);

			if(!v->scripts){
				v->error = "Script archive unavailable";
				goto failed;
			}

			if(archive_read(v->scripts, name, &data, &sz) != ARCHIVE_OK){
				v->error = "Text table resource not found";
				goto failed;
			}

			rc = text_table_decode(&v->names, data, sz, stride, 256);

			free(data);

			if(rc != TEXT_TABLE_OK){
				v->error = "Text table decode failed";
				goto failed;
			}

			tl_log(TL_LOG_DEBUG,
				"Loaded text table: %s (%zu entries, stride=%zu)\n",
				name, v->names.count, v->names.stride);

				break;
		}
		
		case 0x1a:
			if (n != 3) goto malformed;

			v->auxiliary_return_mode = p[0];
			v->auxiliary_result_word = p[1];
			v->auxiliary_result_byte = p[2];

			break;
		
		case 0x1b: {
			char buffer[256];
			unsigned index, count, start;

			if (n != 3) goto malformed;

			index = p[0];
			count = p[1];
			start = p[2];

			if (start + count > 256) goto malformed;

			for (unsigned j = 0; j < count; j++)
				buffer[j] =
					(char)(v->variables[start + j] & 0xff);

			buffer[count] = '\0';

			if (text_table_set(&v->names, index, buffer) != 0) goto failed;
			
			tl_log(TL_LOG_DEBUG,"Text table [%u] = \"%s\"\n", index, buffer);

			break;
		}

		case 0x23: {
			uint8_t record;
			tl_save s = {0};

			if (n != 3) goto malformed;

			record = (uint8_t)((p[0] + 0x54) * 3 + p[1]);

			if (!v->save_path) {
				v->error = "SAVE path not configured";
				goto failed;
			}

			memcpy(s.flags, v->flags, sizeof s.flags);
			memcpy(s.flags2, v->flags2, sizeof s.flags2);
			memcpy(s.byte_variables, v->byte_variables,
				   sizeof s.byte_variables);
			memcpy(s.variables, v->variables, sizeof s.variables);
			memcpy(s.settings, v->settings, sizeof s.settings);

			s.primary_checkpoint = v->primary_checkpoint;
			s.secondary_checkpoint = v->secondary_checkpoint;
			s.continuation_pc = v->continuation_pc;
			s.script_context = v->script_context;

			memcpy(s.primary_script, v->primary_script, 9);
			memcpy(s.secondary_script, v->secondary_script, 9);

			if (save_write(v->save_path, record, &s) != 0) {
				v->error = "Unable to write SAVE record";
				goto failed;
			}

			tl_log(TL_LOG_DEBUG,
					"Saved state: record=%u context=%d\n",
					(unsigned)record, v->script_context);

			break;
		}

		case 0x24: {
			uint8_t record;
			uint8_t mode;
			tl_save s = {0};

			if (n != 3) goto malformed;

			record = (uint8_t)((p[0] + 0x54) * 3 + p[1]);
			mode = p[2];

			if (!v->save_path) {
				v->error = "SAVE path not configured";
				goto failed;
			}

			if (save_read(v->save_path, record, &s) != 0) {
				v->error = "Unable to read SAVE record";
				goto failed;
			}

			if (mode == 0) {
				char name[9];
				int previous_context = v->script_context;

				if (s.script_context != 0 &&
					s.script_context != 1) {
					v->error = "Invalid saved script context";
					goto failed;
				}

				memcpy(name,
					   s.script_context
						   ? s.secondary_script
						   : s.primary_script,
					   sizeof name);

				name[8] = '\0';

				if (vm_change_script(v, name) != 0) {
					v->script_context = previous_context;
					v->error = "Unable to load saved script";
					goto failed;
				}

				size_t checkpoint = s.script_context
					? s.secondary_checkpoint
					: s.primary_checkpoint;

				if (vm_validate_checkpoint(&v->script, checkpoint) != 0) {
					tl_log(TL_LOG_ERROR,
						   "[SAVE] Invalid checkpoint: %s @ %04zx\n",
						   name, checkpoint);

					v->error = "Invalid saved checkpoint; save may "
							   "belong to a different language or "
							   "game version";

					goto failed;
				}

				v->return_depth = 0;

				v->input_waiting = 0;
				v->menu_active = 0;
				v->menu_mouse_down = 0;
				v->menu_selected = 0xffff;
				v->menu_pressed = 0xffff;

				v->wait_duration = 0;
				v->wait_blocking = 0;

				memset(v->menu_history, 0, sizeof v->menu_history);
				v->menu_history_next = 0;

				for (unsigned j = 0; j < TL_TEXT_WINDOWS; j++) {
					v->windows[j].visible = 0;
					v->windows[j].state = 0;
					v->windows[j].background_valid = 0;
				}

				v->auxiliary_enabled = 0;

				graphics_fade(g, 1, now, 533);
			}

			memcpy(v->primary_script, s.primary_script, 9);
				memcpy(v->secondary_script, s.secondary_script, 9);

			v->primary_checkpoint = s.primary_checkpoint;
			v->secondary_checkpoint = s.secondary_checkpoint;
			v->continuation_pc = s.continuation_pc;
			v->script_context = s.script_context;

			memcpy(v->flags, s.flags, sizeof v->flags);
			memcpy(v->flags2, s.flags2, sizeof v->flags2);
			memcpy(v->byte_variables, s.byte_variables,
				   sizeof v->byte_variables);
			memcpy(v->variables, s.variables, sizeof v->variables);

			tl_log(TL_LOG_DEBUG,
				"LOAD: slot=%u mode=%u context=%u\n"
				"  Primary:   %s @ %04x\n"
				"  Secondary: %s @ %04x\n"
				"  Return PC: %04x\n"
				"  Active PC: %04zx\n",
				(unsigned)record,
				(unsigned)mode,
				(unsigned)s.script_context,
				s.primary_script,
				(unsigned)s.primary_checkpoint,
				s.secondary_script,
				(unsigned)s.secondary_checkpoint,
				(unsigned)s.continuation_pc,
				v->script.pc);

			break;
		}

		case 0x28:{
			unsigned label;
			size_t offset;

			if(n!=2) goto malformed;

			label=be(p);

			if(dat_label(&v->script,label,&offset)!=DAT_OK){
				v->error="dat_label failed";
				goto failed;
			}

			if(dat_seek(&v->script,offset)!=DAT_OK){
				v->error="dat_seek failed";
				goto failed;
			}

			break;
		}

		case 0x29: {
			if (n != 0) goto malformed;

			size_t checkpoint = v->script_context
				? v->secondary_checkpoint
				: v->primary_checkpoint;

			if (checkpoint != 0) {
				if (dat_validate_offset(&v->script,
										checkpoint) != DAT_OK) {
					tl_log(TL_LOG_ERROR,
						   "[SAVE] Invalid checkpoint: %s @ %04zx\n",
						   v->script_context
							   ? v->secondary_script
							   : v->primary_script,
						   checkpoint);

					v->error = "Invalid saved checkpoint; save may "
							   "belong to a different language or "
							   "game version";
					goto failed;
				}

				v->return_depth = 0;

				if (vm_validate_checkpoint(&v->script, checkpoint) != 0) goto failed;
			}

			break;
		}
	
		case 0x2b: {
			unsigned label;
			size_t offset;
			size_t return_address;

			if (n != 2) goto malformed;

			if (v->return_depth >= TL_RETURN_STACK_CAPACITY){
				v->error = "Return stack overflow";
				goto failed;
			}

			label = be(p);
			return_address = v->script.pc;

			if (dat_label(&v->script, label, &offset) != DAT_OK){
				v->error = "Invalid subroutine label";
				goto failed;
			}

			if (dat_seek(&v->script, offset) != DAT_OK){
				v->error = "Invalid subroutine address";
				goto failed;
			}

			v->return_stack[v->return_depth++] = return_address;

			break;
		}
		
		case 0x30:
			if (n != 0) goto malformed;

			for (unsigned j = 0; j < TL_TEXT_WINDOWS; j++) {
				v->windows[j].visible = 0;
				v->windows[j].state = 0;
				v->windows[j].background_valid = 0;
			}

			canvas_clear(&v->graphics->surface[0], 0);
			break;

	case 0x31:case 0x32:case 0x34:case 0x35:
		if(n)goto malformed;
		if(i->opcode==0x31)graphics_blank(g,1);
		if(i->opcode==0x34)graphics_blank(g,0);
		if(i->opcode==0x32){memset(g->display,0,sizeof g->display);graphics_blank(g,0);graphics_fade(g,0,now,533);}
		if(i->opcode==0x35)graphics_fade(g,1,now,533);
		break;
 case 0x33:{
  const uint8_t *z=memchr(p,0,n);char name[13];size_t len,sz;uint8_t *data;unsigned flags;int x=0,y=0,rc;mrs_image im={0};
  if(!z)goto malformed;
  len=(size_t)(z-p);if(!len||len>8||n<len+2)goto malformed;
  flags=z[1];if(flags&~3u)goto unsupported;
  if(n!=len+2+((flags&2)?4:0))goto malformed;
  memcpy(name,p,len);memcpy(name+len,".MRS",5);
  if(flags&2){x=be(z+2);y=be(z+4);if(x>=640||y>=400)goto unsupported;}
  if(archive_read(v->images,name,&data,&sz)!=ARCHIVE_OK){v->error="MRS resource not found/readable";goto failed;}
  rc=mrs_decode(data,sz,&im);free(data);if(rc!=MRS_OK){v->error="MRS decode failed";goto failed;}
	if(!(flags&2)){
		x=im.header[8]|(im.header[9]<<8);
		y=im.header[10]|(im.header[11]<<8);
	}
  /* Match the original engine's index-zero remapping. */
	for (size_t j = 0;
		 j < (size_t)im.width * im.height; j++) {
		if (im.pixels[j] == 0)
			im.pixels[j] = 247;
	}

	memcpy(im.palette[247], im.palette[0], 3);
  rc = graphics_load(g, flags & 1, &im, x, y);
  mrs_free(&im);
  
  if(rc) goto failed;
  break;}
  
		case 0x36: {
			uint16_t sx, sy, w, h, dx, dy;

			if (n < 16) goto malformed;

			sx = be(p + 3);
			sy = be(p + 5);
			w  = be(p + 7);
			h  = be(p + 9);
			dx = be(p + 12);
			dy = be(p + 14);

			if (vm_resolve(v, &sx) ||
				vm_resolve(v, &sy) ||
				vm_resolve(v, &w)  ||
				vm_resolve(v, &h)  ||
				vm_resolve(v, &dx) ||
				vm_resolve(v, &dy))
				goto failed;

			sx &= 0xfff8;
			dx &= 0xfff8;

			switch (p[0]) {
				case 0x00:
				case 0x02: {
					int key = -1;

					if (n != 16) goto malformed;

					if (p[0] == 0x02) key = p[1] == 0 ? 247 : p[1];

					if (graphics_blit(
							g, p[2], p[11],
							sx, sy, w, h,
							dx, dy, key)) goto failed;

					break;
				}
					
				case 0x16:
				case 0x17: {
					if (n != 22) goto malformed;

					uint16_t parameter1 = be(p + 16);
					uint16_t parameter2 = be(p + 18);
					uint16_t parameter3 = be(p + 20);

					if (vm_resolve(v, &parameter1) != 0 ||
						vm_resolve(v, &parameter2) != 0 ||
						vm_resolve(v, &parameter3) != 0) goto malformed;

					if (graphics_transition_start(
							v->graphics,
							p[0], p[1],
							p[2], p[11],
							sx, sy,
							w, h,
							dx, dy,
							parameter1,
							parameter2,
							parameter3,
							now) != 0) goto failed;

					break;
				}

				case 0x1d: {
					uint16_t spacing, block, duration;

					if (n != 22)
						goto malformed;

					spacing  = be(p + 16);
					block    = be(p + 18);
					duration = be(p + 20);

					if (vm_resolve(v, &spacing) ||
						vm_resolve(v, &block) ||
						vm_resolve(v, &duration))
						goto failed;

					if (graphics_dissolve(
							g, p[2],
							sx, sy, w, h,
							dx, dy,
							p[1], p[11],
							spacing, block, duration,
							now))
						goto failed;

					break;
				}

				default:
					goto unsupported;
			}

			break;
		}
		
		case 0x38: {
			char filename[13];
			size_t len = 0;

			uint8_t *data = NULL;
			size_t size = 0;

			while (len < n && p[len] != 0){
				len++;
			}

			if (!len || len > 8 || n != len + 2) goto malformed;

			snprintf(filename, sizeof filename,
					 "%.*s.MRS", (int)len, (const char *)p);

			if (archive_read(v->images, filename,
							 &data, &size) != ARCHIVE_OK) {
				v->error = "Unable to read animation";
				goto failed;
			}

			int result = animation_load(&v->animation,
										data, size);

			free(data);

			if (result != 0) {
				v->error = "Unable to decode animation";
				goto failed;
			}

			break;
		}
		
		case 0x39:
			if (n != 0) goto malformed;

			animation_disable_all(&v->animation,
								  &g->surface[0]);
			break;
		
		case 0x3a: {
			if (n != 10) goto malformed;

			uint8_t color = p[0];
			unsigned surface = p[1] >> 2;
			unsigned mode = p[1] & 3;

			uint16_t x = be(p + 2);
			uint16_t y = be(p + 4);
			uint16_t width = be(p + 6);
			uint16_t height = be(p + 8);

			if (vm_resolve(v, &x) ||
				vm_resolve(v, &y) ||
				vm_resolve(v, &width) ||
				vm_resolve(v, &height)) goto malformed;

			switch (mode) {
				case 0:
					if (graphics_fill(v->graphics, surface,
									  x, y, width, height, color)) goto failed;
					break;
					
				case 1:
					if (graphics_xor_rect(v->graphics, surface,
										  x, y, width, height, color))
						goto failed;
					break;

				default:
					goto unsupported;
			}

			break;
		}

		case 0x3c:
			if(n!=5) goto malformed;
			switch(p[0]){
				case 0: {
					unsigned index = p[1] ? p[1] : 247;

					if (index != 255) {
						g->surface[0].palette[index][0] = (uint8_t)(p[3] * 17);
						g->surface[0].palette[index][1] = (uint8_t)(p[4] * 17);
						g->surface[0].palette[index][2] = (uint8_t)(p[2] * 17);
					}

					break;
				}
				case 1:
					graphics_activate(g);
					break;
				case 2:
					graphics_save_palette(v->graphics);
					break;

				case 3:
					graphics_restore_palette(v->graphics);
					break;
				case 4:
					graphics_fade(g,0,now,(uint32_t)p[1]*8000/15);
					break;
				case 5:
					if(graphics_copy_palette(g,1,0)) goto failed;
					break;
				default:
					goto unsupported;
			}
			break;
			
			case 0x40:
			case 0x41: {
				if (n != 5) goto malformed;

				uint8_t *flags = i->opcode == 0x40
							   ? v->flags2
							   : v->flags;

				if (flags[p[0]] & p[1]) {
					size_t offset;

					if (dat_label(&v->script, be(p + 2), &offset) != DAT_OK) goto failed;

					if (dat_seek(&v->script, offset) != DAT_OK) goto failed;
				}

				break;
			}
			
		case 0x42: {
			const uint8_t *table;
			size_t pos = 0;
			int matched = 1;

			if (n != 3 || p[0] >= 64) goto malformed;

			table = v->condition_tables[p[0]];

			while (pos < 64 && table[pos] != 0xff) {
				unsigned index;
				unsigned count;

				if (64 - pos < 2) goto malformed;

				index = table[pos++];
				count = table[pos++];

				if (count > 64 - pos ||
					index + count > 256) goto malformed;

				for (unsigned j = 0; j < count; j++) {
					uint8_t mask = table[pos + j];

					if ((v->flags2[index + j] & mask) != mask) {
						matched = 0;
						break;
					}
				}

				if (!matched) break;

				pos += count;
			}

			if (matched) {
				size_t target;

				if (pos >= 64) goto malformed;

				if (dat_label(&v->script, be(p + 1),
							  &target) != DAT_OK) goto failed;

				if (dat_seek(&v->script, target) != DAT_OK) goto failed;
			}

			break;
		}
			
		case 0x43: {
			if (n != 5) goto malformed;

			int8_t value = (int8_t)v->byte_variables[p[0]];
			uint8_t op = p[1];
			int8_t compare = (int8_t)p[2];
			int condition;

			switch (op) {
				case 0:
					condition = (value <= compare);
					break;

				case 1:
					condition = (value == compare);
					break;

				default:
					condition = (value >= compare);
					break;
			}

			if (condition) {
				size_t offset;

				if (dat_label(&v->script, be(p + 3),
							  &offset) != DAT_OK) goto failed;

				if (dat_seek(&v->script, offset) != DAT_OK)
					goto failed;
			}

			break;
		}
			
		case 0x44: {
			int16_t value;
			int16_t compare;
			int condition;
			size_t target;

			if (n != 6) goto malformed;

			value = (int16_t)v->variables[p[0]];
			compare = (int16_t)be(p + 2);

			switch (p[1]) {
				case 0:
					condition = value <= compare;
					break;

				case 1:
					condition = value == compare;
					break;

				default:
					condition = value >= compare;
					break;
			}

			if (condition) {
				if (dat_label(&v->script, be(p + 4),
							  &target) != DAT_OK) goto malformed;

				if (dat_seek(&v->script, target) != DAT_OK) goto malformed;
			}

			break;
		}
		
		case 0x45: {
			if (n != 4) goto malformed;

			uint8_t index = p[0];
			uint8_t value = p[1];

			if (index >= TL_SETTINGS_COUNT) goto malformed;

			if (v->settings[index] == value) {
				size_t offset;

				if (dat_label(&v->script, be(p + 2),
							  &offset) != DAT_OK)
					goto failed;

				if (dat_seek(&v->script, offset) != DAT_OK)
					goto failed;
			}

			break;
		}
		
		case 0x48: {
			if (n != 2) goto malformed;

			v->flags2[p[0]] |= p[1];

			break;
		}

	case 0x49:
		if(n!=3) goto malformed;

		if(p[2]){
			v->flags[p[0]] |= p[1];
		}else{
			v->flags[p[0]] &= (uint8_t)~p[1];
		}
		break;
		
		case 0x4a: {
			size_t pos = 1;
			unsigned table;

			if (n < 2 || n > 65) goto malformed;

			table = p[0];

			if (table >= 64) goto malformed;

			while (pos < n && p[pos] != 0xff) {
				unsigned index;
				unsigned count;

				if (n - pos < 2) goto malformed;

				index = p[pos++];
				count = p[pos++];

				if (count > n - pos ||
					index + count > 256)
					goto malformed;

				pos += count;
			}

			if (pos >= n || pos + 1 != n) goto malformed;

			memcpy(v->condition_tables[table], p + 1, n - 1);

			break;
		}
		
	case 0x4B:
		if (n != 2) goto malformed;

		if (p[1] == 0){
			v->byte_variables[p[0]] = 0;
		}else{
			v->byte_variables[p[0]] += p[1];
		}

		break;
	// vm_add_or_reset_word
	case 0x4C: {
		if (n != 3) goto malformed;

		uint8_t index = p[0];
		uint16_t value = be(p + 1);

		if (value == 0){
			v->variables[index] = 0;
		}else{
			v->variables[index] += value;
		}

		break;
	}
	
	case 0x4d:
		if (n != 2) goto malformed;

		if (p[0] >= TL_SETTINGS_COUNT){
			v->error = "Invalid settings index";
			goto failed;
		}

		v->settings[p[0]] = p[1];
		break;
		
		case 0x52: {
			char name[9];
			size_t len = 0;

			while (len < n && p[len] != 0){
				len++;
			}

			if (len == 0 || len > 8 || n != len + 2) goto malformed;

			memcpy(name, p, len);
			name[len] = '\0';

			size_t continuation = v->script.pc;
			int previous_context = v->script_context;

			v->script_context = 1;

			if (vm_change_script(v, name) != 0) {
				v->script_context = previous_context;
				v->error = "Unable to change script";
				goto failed;
			}

			v->continuation_pc = continuation;

			break;
		}
		
		case 0x53: {
			if (n != 3) goto malformed;

			if (!v->end_path) goto failed;

			uint8_t mode = p[0];
			uint8_t index = p[1];
			uint8_t value = p[2];

			if (mode != 1 && mode != 2) {
				FILE *f = fopen(v->end_path, "rb");

				if (!f) goto failed;

				size_t count = fread(v->endings, 1,
									 sizeof v->endings, f);

				fclose(f);

				if (count != sizeof v->endings) goto failed;
			}

			if (mode != 2)
				v->endings[index] = value;

			FILE *f = fopen(v->end_path, "r+b");

			if (!f) goto failed;

			size_t count = fwrite(v->endings, 1,
								  sizeof v->endings, f);

			int result = fclose(f);

			if (count != sizeof v->endings || result != 0) goto failed;

			break;
		}

	case 0x54:{
		size_t offset;

		if(n!=5) goto malformed;

		if(p[0]==0){
			if(vm_load_end(v)){
				v->error="unable to read END file";
				goto failed;
			}
		}

		if(v->endings[p[1]]==p[2]){
			if(dat_label(&v->script,be(p+3),&offset)!=DAT_OK ||
				dat_seek(&v->script,offset)!=DAT_OK){
				v->error="invalid conditional jump target";
				goto failed;
			}
		}

		break;
	}
	
		case 0x61: {
			const uint8_t *z;
			size_t len;
			char name[9] = {0};

			if (n < 3) goto malformed;

			z = memchr(p, 0, n);
			if (!z) goto malformed;

			len = (size_t)(z - p);

			if (!len || len > 8 || n != len + 3) goto malformed;

			if (!v->settings[7] ||
				v->settings[10] ||
				!v->audio)
				break;

			memcpy(name, p, len);

			v->midi_playing = 0;
			audio_midi_stop(v->audio);

			if (audio_midi_load(v->audio, name) != 0) {
				tl_log(TL_LOG_WARNING, "MIDI loading failed: %s\n", name);
				break;
			}

			if (p[len + 1] == 0) {
				audio_midi_play(v->audio);
				v->midi_playing = 1;
			}

			break;
		}

		case 0x62:
			if (n != 0) goto malformed;

			if (!v->settings[7] ||
				v->settings[10] ||
				!v->audio)
				break;

			audio_midi_play(v->audio);
			v->midi_playing = 1;

			break;

		case 0x63:
			if (n != 0) goto malformed;

			if (v->audio) audio_midi_stop(v->audio);

			v->midi_playing = 0;

			break;
			
		case 0x66: {
			char name[9] = {0};
			size_t len = 0;

			while (len < n && p[len] != 0)
				len++;

			if (!len || len > 8 || n != len + 2)
				goto malformed;

			if (audio_busy(v->audio)) {
				v->script.pc = i->offset;
				return VM_WAIT;
			}

			memcpy(name, p, len);

			if (strncmp(name, "SE", 2) != 0 &&
				!v->settings[4])
				break;

			if (!v->settings[14] || !v->audio)
				break;

			if (audio_play(v->audio, name) != 0)
				tl_log(TL_LOG_WARNING, "Audio playback failed: %s\n",
						name);

			break;
		}
		
		case 0x67:
			if (n != 0) goto malformed;

			if (v->settings[14] && audio_busy(v->audio)) {
				v->script.pc = i->offset;
				return VM_WAIT;
			}

			break;
	
		case 0x70:
		case 0x71: {
			size_t pos = 0;
			int terminated = 0;
			int text_mode = 0;
			int positioned = (i->opcode == 0x71);
			int positioned_x = 0;
			int positioned_y = 0;

			/* Reset menu selection history when dialogue is displayed. */
			if (!positioned) {
				memset(v->menu_history, 0, sizeof v->menu_history);
				v->menu_history_next = 0;
			}

			if (!v->font) goto failed;

			if (v->current_window >= TL_TEXT_WINDOWS) goto malformed;

			tl_window_style *w = &v->windows[v->current_window];
			tl_canvas *canvas = &g->surface[0];

			if (positioned) {
				uint16_t x, y;

				if (n < 5) goto malformed;

				x = be(p);
				y = be(p + 2);

				if (vm_resolve_extended(v, &x) != 0 ||
					vm_resolve_extended(v, &y) != 0) goto malformed;

				positioned_x = x;
				positioned_y = (int)y - 2;

				pos = 4;
			}

			int *cursor_x = positioned
				? &positioned_x : &w->cursor_x;

			int *cursor_y = positioned
				? &positioned_y : &w->cursor_y;

			while (pos < n && !terminated) {
				uint8_t cmd = p[pos++];
				char ch;
				const char *word = &ch;
				size_t word_length = 1;
				int advance;

				if (text_mode) {
					if (cmd == 0x00) {
						text_mode = 0;
						continue;
					}

					if (positioned) {
						ch = (char)cmd;
					} else {
						if (cmd == ' ') {
							*cursor_x += v->font->size / 2;
							continue;
						}

						/* Collect a word, stopping after a hyphen. */
						size_t start = pos - 1;

						while (pos < n &&
							   pos - start < 255 &&
							   p[pos] != 0 &&
							   p[pos] != ' ' &&
							   p[pos - 1] != '-') {
							pos++;
						}

						word = (const char *)(p + start);
						word_length = pos - start;
					}
				} else {
					switch (cmd) {
						case 0x00:
							terminated = 1;
							continue;

						case 0x01: {
							/* Set foreground color for all windows. */
							if (pos >= n) goto malformed;

							uint8_t color = p[pos++];

							for (unsigned j = 0;
								 j < TL_TEXT_WINDOWS; j++) {
								v->windows[j].foreground = color;
							}

							continue;
						}

						case 0x03:
							/* Clear window and reset cursor. */
							w->cursor_x = w->reset_x;
							w->cursor_y = w->text_top;

							if (w->fill_override || w->visible) {
								for (int y = w->text_top;
									 y < w->text_bottom; y++) {
									if (y < 0 || y >= TL_HEIGHT)
										continue;

									for (int x = w->text_left;
										 x < w->text_right; x++) {
										if (x < 0 || x >= TL_WIDTH)
											continue;

										canvas->pixels[
											y * TL_WIDTH + x
										] = w->background;
									}
								}
							}

							continue;

						case 0x04: {
							/* Display speaker name from text table. */
							if (pos >= n) goto malformed;

							if (!positioned && vm_window_open(v, w) < 0) goto failed;

							const char *name = text_table_get(
								&v->names, p[pos++]
							);

							if (!name) goto failed;

							size_t len = 0;

							while (len < v->names.stride &&
								   name[len] != '\0') {
								len++;
							}

							int cell_width = v->font->size / 2;
							int field_width =
								v->names.stride * cell_width;

							int x = w->text_left + 1;
							int y = w->cursor_y + 2;

							if (len > 0 && name[len - 1] == ':') {
								/* Center name, keeping colon at end. */
								int name_width = font_measure(
									v->font, name, len - 1
								);

								if (name_width < 0) goto failed;

								int available =
									field_width - cell_width;

								int offset =
									(available - name_width) / 2;

								if (offset < 0) offset = 0;

								if (font_draw(
										v->font, canvas,
										x + offset, y,
										name, len - 1,
										w->foreground
									) < 0) goto failed;

								if (font_draw(
										v->font, canvas,
										x + available, y,
										":", 1,
										w->foreground
									) < 0) goto failed;
							} else {
								if (font_draw(
										v->font, canvas,
										x, y,
										name, len,
										w->foreground
									) < 0) goto failed;
							}

							w->cursor_x = x + field_width;
							w->reset_x = w->cursor_x;

							continue;
						}

						case 0x05:
							vm_window_close(v, w);
							continue;

						case 0x06:
							/* Newline. */
							w->cursor_x = w->reset_x;
							w->cursor_y += v->font->size + 4;
							continue;

						case 0x07:
						case 0x08:
							/* Enable or disable animation object. */
							if (pos >= n) goto malformed;

							animation_enable(
								&v->animation,
								canvas,
								p[pos++],
								cmd == 0x07
							);

							continue;

						case 0x09:
						case 0x0a: {
							/* Insert formatted numeric variable. */
							char number[272];

							if (n - pos < 3) goto malformed;

							unsigned index = p[pos++];
							unsigned width = p[pos++];
							unsigned padding = p[pos++];

							int value = (cmd == 0x09)
								? (int8_t)v->byte_variables[index]
								: (int16_t)v->variables[index];

							int length = snprintf(
								number, sizeof number,
								padding ? "%0*d" : "%*d",
								(int)width, value
							);

							if (length < 0 ||
								(size_t)length >= sizeof number) goto failed;

							if (!positioned && vm_window_open(v, w) < 0) goto failed;

							for (int j = 0; j < length; j++) {
								advance = font_draw(
									v->font,
									canvas,
									*cursor_x,
									*cursor_y + (positioned ? 2 : 0),
									&number[j],
									1,
									w->foreground
								);

								if (advance < 0) goto failed;

								*cursor_x += advance;
							}

							continue;
						}

						case 0x0c:
							/* Insert low byte of word variable. */
							if (pos >= n) goto malformed;

							ch = (char)(
								v->variables[p[pos++]] & 0xff
							);

							break;

						case 0x0d:
							/* Reset horizontal cursor. */
							w->reset_x = w->text_left;
							w->cursor_x = w->text_left;
							continue;

						case 0xff:
							/* Enter ordinary text mode. */
							text_mode = 1;
							continue;

						default:
							if (cmd < 0x10) goto unsupported;

							ch = (char)cmd;
							break;
					}
				}

				if (word_length == 0 || word[0] == '\0')
					continue;

				if (positioned) {
					/* Positioned text does not wrap. */
					advance = font_draw(
						v->font,
						canvas,
						*cursor_x,
						*cursor_y + 2,
						word,
						word_length,
						w->foreground
					);

					if (advance < 0) goto failed;

					*cursor_x += advance;
				} else {
					if (vm_window_open(v, w) < 0) goto failed;

					int word_width = font_measure(
						v->font, word, word_length
					);

					if (word_width < 0) goto failed;

					/* Wrap before drawing the word. */
					if (*cursor_x + word_width >= w->text_right) {
						*cursor_x = w->reset_x;
						*cursor_y += v->font->size + 4;
					}

					advance = font_draw(
						v->font,
						canvas,
						*cursor_x + 1,
						*cursor_y + 2,
						word,
						word_length,
						w->foreground
					);

					if (advance < 0) goto failed;

					*cursor_x += word_width;
				}
			}

			if (!positioned) {
				if (!terminated) goto malformed;

				/* Accept trailing NUL padding. */
				while (pos < n && p[pos] == 0) {
					pos++;
				}

				if (pos != n) goto unsupported;
			}

			break;
		}
		case 0x72:
			if (n != 1) goto malformed;

			v->windows[v->current_window].immediate_text = p[0];
			break;
		
		case 0x73:
			if (n != 1)
				goto malformed;

			v->font_flags = p[0];

			if (v->font) {
				tl_font_mode mode = (p[0] & 1)
					? TL_FONT_BOLD
					: TL_FONT_NORMAL;

				if (font_select(v->font, mode))
					goto failed;
			}

			break;

		case 0x75: {
			uint8_t background;

			if (n != 3) goto malformed;

			background = p[0] ? p[0] : 247;

			v->auxiliary_foreground = p[1];

			for (int j = 0; j < TL_TEXT_WINDOWS; j++) {
				v->windows[j].background = background;
				v->windows[j].fill_override = p[2];
			}

			break;
		}
		
		case 0x82: {
			if (n != 9 || p[8] >= TL_TEXT_WINDOWS) goto malformed;

			tl_window_style *window = &v->windows[p[8]];

			window->x = be(p);
			window->y = be(p + 2);
			window->width = be(p + 4);
			window->height = (be(p + 6) / 20) * 20;

			window->text_left = window->x + 16;
			window->text_top = window->y + 10;

			window->text_right = window->x + window->width - 16;
			window->text_bottom = window->y + window->height - 10;

			window->cursor_x = window->text_left;
			window->cursor_y = window->text_top;
			window->reset_x = window->text_left;

			v->current_window = p[8];

			tl_log(TL_LOG_DEBUG,"Configured window %u: %dx%d at (%d,%d)\n",
				   v->current_window,
				   window->width, window->height,
				   window->x, window->y);

			break;
		}
		
		case 0x83:
		case 0x89:
			if (n != 2) goto malformed;

			v->wait_start = now;
			v->wait_duration = (uint32_t)be(p) * 18u;
			v->wait_blocking = (i->opcode == 0x83);

			break;
			
		case 0x16:
		case 0x84:
		case 0x87: {
			const uint8_t *z = memchr(p, 0, n);
			char name[13];
			size_t len, sz;
			uint8_t *data;
			mrs_image im = {0};

			if (!z) goto malformed;

			len = (size_t)(z - p);

			if (!len || len > 8) goto malformed;

			memcpy(name, p, len);
			memcpy(name + len, ".MRS", 5);

			if (archive_read(v->images, name, &data, &sz)
					!= ARCHIVE_OK) {
				v->error = "Window skin not found";
				goto failed;
			}

			mrs_result rc = mrs_decode(data, sz, &im);
			free(data);

			if (rc != MRS_OK) {
				v->error = "Window skin decode failed";
				goto failed;
			}

			for (unsigned y = 0; y < im.height; y++) {
				for (unsigned x = 0; x < im.width; x++) {
					uint8_t *pixel =
						&im.pixels[y * im.width + x];

					if (x < im.width / 2) {
						if (*pixel == 15)
							*pixel = 255;
					} else {
						if (*pixel != 0)
							*pixel = 255;
					}
				}
			}

			mrs_image *target;

			if (i->opcode == 0x87) {
				if (im.width != 32 || im.height != 32) {
					mrs_free(&im);
					v->error = "Invalid click marker dimensions";
					goto failed;
				}

				target = &v->click_marker;
			} else if (i->opcode == 0x16) {
				target = &v->auxiliary_skin;
			} else {
				target = &v->window_skin[v->window_skin_slot];
			}

			mrs_free(target);
			*target = im;

			tl_log(TL_LOG_DEBUG,"Loaded %s: %s (%ux%u)\n",
				   i->opcode == 0x87 ? "click marker" :
				   i->opcode == 0x16 ? "auxiliary skin" :
									   "window skin",
				   name, im.width, im.height);

			break;
		}
		
		case 0x85: {
			if (n != 2 || p[1] >= TL_TEXT_WINDOWS) goto malformed;

			tl_window_style *window = &v->windows[p[1]];

			if (window->visible) vm_window_close(v, window);

			window->enabled = (p[0] == 0);

			break;
		}
		
		case 0x86: {
			if (n != 6 || p[5] >= TL_TEXT_WINDOWS) goto malformed;

			tl_window_style *window = &v->windows[p[5]];

			window->marker_x = be(p);
			window->marker_y = be(p + 2);
			window->marker_parameter = p[4];

			tl_log(TL_LOG_DEBUG,"Configured window %u marker: (%d,%d), parameter=%d\n",
				   (unsigned)p[5],
				   window->marker_x,
				   window->marker_y,
				   window->marker_parameter);

			break;
		}
		
		case 0x8a:
			if (n != 0) goto malformed;

			v->wait_blocking = (v->wait_duration != 0);
			break;
		
		case 0x91: {
			size_t offset;

			if (n != 0) goto malformed;

			if (!v->return_depth){
				v->error = "Return stack underflow";
				goto failed;
			}

			offset = v->return_stack[v->return_depth - 1];

			if (dat_seek(&v->script, offset) != DAT_OK){
				v->error = "Invalid return address";
				goto failed;
			}

			v->return_depth--;

			break;
		}
		
		case 0x92: {
			char name[9];

			if (n != 0) goto malformed;

			memcpy(name, v->primary_script, sizeof name);

			int previous_context = v->script_context;
			v->script_context = 0;

			if (vm_change_script(v, name) != 0) {
				v->script_context = previous_context;
				v->error = "Unable to restore primary script";
				goto failed;
			}

			if (dat_validate_offset(&v->script,
									v->continuation_pc) != DAT_OK) {
				tl_log(TL_LOG_ERROR,
					   "[VM] Invalid continuation: %s @ %04zx\n",
					   name, (size_t)v->continuation_pc);

				v->error = "Invalid script continuation; save may "
						   "belong to a different language or "
						   "game version";

				goto failed;
			}

			if (dat_seek(&v->script, v->continuation_pc) != DAT_OK) {
				v->error = "Invalid script continuation";
				goto failed;
			}

			v->return_depth = 0;

			break;
		}
	
		case 0x94: {
			if (n < 3) goto malformed;

			unsigned type = p[0];
			unsigned index = p[1];
			unsigned maximum = p[2];

			unsigned value = rand() % (maximum + 1u);

			if (type == 0)
				v->byte_variables[index] = (uint8_t)value;
			else
				v->variables[index] = (uint16_t)value;

			break;
		}
		
		case 0x95: {
			if (n != 6) goto malformed;

			unsigned type = p[0];
			unsigned start = be(p + 1);
			unsigned count = be(p + 3);
			unsigned value = p[5];

			switch (type) {
				case 0:
				case 1: {
					uint8_t *flags =
						type == 0 ? v->flags : v->flags2;

					if (start + count > 2048) goto malformed;

					for (unsigned j = start; j < start + count; j++) {
						uint8_t mask = (uint8_t)(1u << (j & 7));

						if (value){
							flags[j >> 3] |= mask;
						}else{
							flags[j >> 3] &= (uint8_t)~mask;
						}
					}

					break;
				}

				case 2:
					if (start + count > 256) goto malformed;

					memset(v->byte_variables + start, value, count);
					break;

				case 3:
					if (start + count > 256) goto malformed;

					for (unsigned j = start; j < start + count; j++){
						v->variables[j] = (uint16_t)value;
					}

					break;

				default:
					break;
			}

			break;
		}
	
		case 0x98:{
			unsigned dest, op;
			size_t pos = 2;
			uint32_t sum = 0, term = 0;
			uint16_t value;

			if(n < 3) goto malformed;

			dest = be(p) & 0x7fff;

			if(dest >= 256) goto unsupported;

			while(pos < n){
				op = p[pos++];

				if(op == 4){
					if(pos != n) goto malformed;

					v->variables[dest] = (uint16_t)(sum + term);
					break;
				}

				if(n-pos < 3) goto malformed;

				value = be(p+pos);
				pos += 2;

				if(op == 8){
					op = 0;
				}else if(vm_resolve_extended(v,&value)){
					v->error = "invalid arithmetic operand";
					goto failed;
				}

				if(p[pos] & 2){
					switch(op){
						case 0: term = value; break;
						case 1: term = 0u-value; break;
						case 2: term *= value; break;
						case 3:
							if(!value) goto malformed;
							term = (uint32_t)((int16_t)term / (int16_t)value);
							break;
						default: goto unsupported;
					}
				}else{
					switch(op){
						case 0: sum += value; break;
						case 1: sum -= value; break;
						case 2:
							sum += term*value;
							term = 0;
							break;
						case 3:
							if(!value) goto malformed;
							sum += (uint32_t)((int16_t)term / (int16_t)value);
							term = 0;
							break;
						default: goto unsupported;
					}
				}
			}

			if(pos != n || p[n-1] != 4) goto malformed;
			break;
		}
		
		case 0x99: {
			size_t pos = 0;

			for (;;) {
				uint16_t lhs, rhs;
				uint8_t op, action;
				int condition;
				size_t target;

				if (n - pos < 5) goto malformed;

				lhs = be(p + pos);
				op = p[pos + 2];
				rhs = be(p + pos + 3);
				pos += 5;

				if (vm_resolve_extended(v, &lhs) != 0 ||
					vm_resolve_extended(v, &rhs) != 0) goto malformed;

				switch (op) {
				case 0:
					condition = lhs == rhs;
					break;

				case 1:
					condition = (int16_t)lhs < (int16_t)rhs;
					break;

				case 2:
					condition = (int16_t)lhs <= (int16_t)rhs;
					break;

				case 3:
					condition = (int16_t)lhs > (int16_t)rhs;
					break;

				case 4:
					condition = (int16_t)lhs >= (int16_t)rhs;
					break;

				case 5:
					condition = lhs != rhs;
					break;

				default:
					condition = 0;
					break;
				}

				if (!condition) break;

				if (pos >= n) goto malformed;

				action = p[pos++];

				if (action == 0xff) break;

				if (action == 0x00) {
					if (n - pos < 2) goto malformed;

					if (dat_label(&v->script, be(p + pos),
								  &target) != DAT_OK) goto malformed;

					if (dat_seek(&v->script, target) != DAT_OK) goto malformed;

					break;
				}

				if (action == 0x01) {
					uint8_t index;
					uint16_t value;

					if (n - pos < 3) goto malformed;

					index = p[pos++];
					value = be(p + pos);

					if (vm_resolve_extended(v, &value) != 0) goto malformed;

					v->variables[index] = value;
					break;
				}

				/* Otherwise, evaluate another comparison. */
			}

			break;
		}
	
		case 0x9D:
			if (n != 2)
				goto malformed;

			if (p[1]) {
				if (graphics_allocate_extra(v->graphics, p[0]) != 0) {
					v->error = "Additional surface allocation failed";
					goto failed;
				}

				tl_log(TL_LOG_DEBUG,"Allocated %u additional graphics surfaces\n", (unsigned)p[0]);
			} else {
				graphics_release_extra(v->graphics);
			}

			break;
			
		case 0xaa: {
			uint16_t bounds[4];

			if (n != 8) goto malformed;

			for (unsigned j = 0; j < 4; j++) {
				bounds[j] = be(p + j * 2);
				vm_resolve(v, &bounds[j]);
			}

			memcpy(v->input_bounds, bounds, sizeof(bounds));

			break;
		}
			
		case 0xa6:
			v->menu_polling = 0;
			v->menu_poll_button = 0;

			if (n != 4) goto malformed;

			v->window_skin_slot = 0;

			v->input_left_label = be(p);
			v->input_right_label = be(p + 2);
			v->input_waiting = 1;

			break;
			
		case 0xa7: {
			if (n != 10) goto malformed;

			v->window_skin_slot = 0;

			int left   = be(p);
			int top    = be(p + 2);
			int right  = be(p + 4);
			int bottom = be(p + 6);

			uint16_t label = be(p + 8);

			left -= v->mouse_offset_x;
			top  -= v->mouse_offset_y;

			if (left < 0) left = 0;
			if (top < 0) top = 0;

			if (v->mouse_x > left &&
				v->mouse_x < right &&
				v->mouse_y > top &&
				v->mouse_y < bottom) {

				size_t offset;

				if (dat_label(&v->script, label,
							  &offset) != DAT_OK) goto failed;

				if (dat_seek(&v->script, offset) != DAT_OK) goto failed;
			}

			break;
		}
				
		case 0xad: {
			uint16_t label;
			uint16_t selected;
			size_t target;

			if (n != 7) goto malformed;

			v->window_skin_slot = 0;

			v->menu_left_label = be(p);
			v->menu_right_label = be(p + 2);

			tl_log(TL_LOG_DEBUG,
				"AD: mode=%u active=%d mouse=(%d,%d) "
				"left=%04x right=%04x count=%u\n",
				v->auxiliary_mode,
				v->menu_active,
				v->mouse_x,
				v->mouse_y,
				v->menu_left_label,
				v->menu_right_label,
				p[6]);

				if (v->auxiliary_mode & 4) {
					/* Persistent interactive menu. */

					v->menu_polling = 0;
					v->menu_poll_button = 0;
					v->menu_move_pending = 0;

					if (vm_menu_load(v, be(p + 4), p[6]) != 0)
						goto malformed;

					v->menu_active = 1;

					tl_log(TL_LOG_DEBUG,
						   "AD: entering persistent menu\n");

					#ifdef __SWITCH__
						v->pointer_input = 0;
					#endif

					if (!v->pointer_input) {
						v->menu_selected = vm_menu_restore(v);
						vm_menu_highlight(v, v->menu_selected);

					} else {
						vm_mouse_motion(v, v->mouse_x, v->mouse_y);
					}

					break;
				}

				/* Nonblocking input polling. */
				if (v->menu_move_pending == 2) {
					v->mouse_x = v->menu_move_x;
					v->mouse_y = v->menu_move_y;
					v->menu_move_pending = 0;

				} else if (v->menu_move_pending == 1) {
					v->menu_move_pending = 2;
				}

				int was_polling = v->menu_polling;
				v->menu_polling = 0;

				if (p[6] != 0) {
					if (vm_menu_load(v, be(p + 4), p[6]) != 0) goto malformed;

					v->menu_polling = 1;

					/* Restore the previous selection or select the first entry. */
					if (!was_polling && !v->pointer_input && !v->menu_move_pending) {
						uint16_t first = vm_menu_restore(v);

						if (first != 0xffff) {
							const tl_menu_entry *e = &v->menu_entries[first];

							v->mouse_x = (e->left + e->right) / 2;
							v->mouse_y = (e->top + e->bottom) / 2;
						}
					}

					v->menu_selected = vm_menu_hit_test( v, v->mouse_x, v->mouse_y);
				}

				if (v->mouse_x < 0 || v->mouse_x >= TL_WIDTH ||
					v->mouse_y < 0 || v->mouse_y >= TL_HEIGHT)
					break;

				if (v->mouse_left_down ||
					(v->menu_poll_button == 1 && !v->menu_move_pending) ||
					(p[6] == 0 && v->confirm_down)) {

					vm_menu_remember(v);

					label = v->menu_left_label;

					v->menu_poll_button = 0;
					v->menu_polling = 0;

				} else if (v->mouse_right_down ||
						   (v->menu_poll_button == 3 && !v->menu_move_pending) ||
						   (p[6] == 0 && v->cancel_down)) {

					vm_menu_remember(v);

					label = v->menu_right_label;

					v->menu_poll_button = 0;
					v->menu_polling = 0;

				} else {
					if (p[6] == 0) break;

					selected = v->menu_selected;

					if (selected == 0xffff) break;

					label = v->menu_entries[selected].destination_label;
				}

			if (dat_label(&v->script, label, &target) != DAT_OK) goto malformed;

			if (dat_seek(&v->script, target) != DAT_OK) goto malformed;

			break;
		}
				
		case 0xae: {
			tl_menu_entry entry;
			size_t target;
			int left, top;

			if (n != 13) goto malformed;

			v->window_skin_slot = 0;

			vm_menu_parse(&entry, p);

			left = entry.left - v->mouse_offset_x;
			top = entry.top - v->mouse_offset_y;

			if (left < 0) left = 0;

			if (top < 0) top = 0;

			if (v->mouse_x > left &&
				v->mouse_x < entry.right &&
				v->mouse_y > top &&
				v->mouse_y < entry.bottom &&
				vm_menu_enabled(v, &entry)) {

				if (dat_label(&v->script,
							  entry.destination_label,
							  &target) != DAT_OK) goto malformed;

				if (dat_seek(&v->script, target) != DAT_OK) goto malformed;
			}

			break;
		}
			
		case 0xff:
			if (n != 0) goto malformed;
			return VM_END;
	
		default: goto unsupported;
 }
 return VM_OK;

	unsupported:
		tl_log(TL_LOG_ERROR,
			   "[VM] Unsupported opcode or operand: %02x %zu",
			   (unsigned)i->opcode, (size_t)n);

		for (size_t j = 0; j < n; j++){
			tl_log(TL_LOG_ERROR, " %02x", (unsigned)p[j]);
		}

		tl_log(TL_LOG_ERROR, " at offset %06zx\n", (size_t)i->offset);

		v->script.pc = i->offset;
		return VM_UNSUPPORTED;

 malformed:v->error="unexpected payload length or format";
 failed:v->script.pc=i->offset;if(!v->error)v->error="graphics operation failed";return VM_ERROR;
}
