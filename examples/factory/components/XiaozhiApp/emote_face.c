// SPDX-License-Identifier: Apache-2.0
#include "emote_face.h"

#include <string.h>
#include "emote_gen_player.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "widget/gfx_anim.h"

// A single off-screen GFX display serves successive visits to Xiaozhi.
// Keep the mapping alive for as long as the decoder references its frames.
static emote_gen_player_handle_t player;
static uint16_t *frame;
static uint16_t *backdrop;
static int first_dirty = EMOTE_SIDE;
static int last_dirty = -1;
static bool active;
static const char *clip;
static const char *TAG = "xiaozhi_face";

static void flush(int x, int y, int x2, int y2, const void *data, emote_gen_player_handle_t handle)
{
    // The GFX render mutex covers all chunks of one frame.
    if (active && data && x >= 0 && y >= 0 && x2 > x && y2 > y &&
            x2 <= EMOTE_SIDE && y2 <= EMOTE_SIDE) {
        const uint16_t *src = data;
        for (int row = y; row < y2; ++row) {
            uint16_t *dst = frame + row * EMOTE_SIDE + x;
            const size_t bytes = (x2 - x) * sizeof(*src);
            if (memcmp(dst, src, bytes)) {
                memcpy(dst, src, bytes);
                if (row < first_dirty) first_dirty = row;
                if (row > last_dirty) last_dirty = row;
            }
            src += x2 - x;
        }
    }
    emote_gen_player_notify_flush_finished(handle);
}

static void update(gfx_disp_event_t event, const void *obj, emote_gen_player_handle_t handle)
{
    // Stop on the render thread without tearing down the display or mapping.
    if (!active && obj && (event == GFX_DISP_EVENT_ONE_FRAME_DONE || event == GFX_DISP_EVENT_PART_FRAME_DONE)) {
        gfx_anim_stop((gfx_obj_t *)obj);
    }
}

static bool start_player(void)
{
    if (player) return true;
    frame = heap_caps_calloc(2 * EMOTE_SIDE * EMOTE_SIDE, sizeof(*frame), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!frame) return false;
    backdrop = frame + EMOTE_SIDE * EMOTE_SIDE;

    const emote_gen_player_config_t config = {
        .flags = {.buff_spiram = true},
        .gfx_emote = {.h_res = EMOTE_SIDE, .v_res = EMOTE_SIDE, .fps = 25},
        .buffers = {.buf_pixels = EMOTE_SIDE * 16},
        .task = {.task_priority = 3, .task_stack = 7168, .task_affinity = -1, .task_stack_in_ext = true},
        .flush_cb = flush,
        .update_cb = update,
    };
    player = emote_gen_player_init(&config);
    if (!player) {
        heap_caps_free(frame);
        frame = NULL;
        return false;
    }
    const emote_gen_player_data_t assets = {
        .type = EMOTE_GEN_PLAYER_SOURCE_PARTITION,
        .source.partition_label = "factory",
        .flags.mmap_enable = true,
    };
    if (emote_gen_player_mount_assets(player, &assets) != ESP_OK) {
        ESP_LOGW(TAG, "No expression pack, using orb");
        return false;
    }
    return true;
}

bool emote_face_play(const char *name)
{
    if (clip && !strcmp(clip, name)) return true;
    if (!start_player() || !emote_gen_player_get_index_count(player)) return false;
    gfx_handle_t gfx = emote_gen_player_get_gfx_handle(player);
    if (gfx_emote_lock(gfx) != ESP_OK) return false;
    active = true;
    first_dirty = 0;
    last_dirty = EMOTE_SIDE - 1;
    esp_err_t result = emote_gen_player_anim_now_name(player, name, true);
    active = result == ESP_OK;
    clip = active ? name : NULL;
    gfx_emote_unlock(gfx);
    if (clip) ESP_LOGI(TAG, "Expression %s", clip);
    return result == ESP_OK;
}

void emote_face_stop(void)
{
    if (!player || !clip) return;
    gfx_handle_t gfx = emote_gen_player_get_gfx_handle(player);
    if (gfx_emote_lock(gfx) == ESP_OK) {
        active = false;
        first_dirty = EMOTE_SIDE;
        last_dirty = -1;
        clip = NULL;
        gfx_emote_unlock(gfx);
    }
}

// Called by the LVGL task when the mode changes. Keep pristine pixels so
// transparent parts of a moving ear or tail restore the exact halo beneath.
void emote_face_set_backdrop(const uint16_t *pixels, int side)
{
    if (!pixels || !clip || side < EMOTE_SIDE) return;
    const int inset = (side - EMOTE_SIDE) / 2;
    for (int y = 0; y < EMOTE_SIDE; ++y) {
        memcpy(backdrop + y * EMOTE_SIDE, pixels + (inset + y) * side + inset,
               EMOTE_SIDE * sizeof(*pixels));
    }
}

void emote_face_present(lv_obj_t *canvas, uint16_t *pixels, int side)
{
    if (!clip || !pixels || side < EMOTE_SIDE) return;
    gfx_handle_t gfx = emote_gen_player_get_gfx_handle(player);
    if (gfx_emote_lock(gfx) != ESP_OK) return;
    const int inset = (side - EMOTE_SIDE) / 2;
    int top = EMOTE_SIDE, bottom = -1, left = EMOTE_SIDE, right = -1;
    if (last_dirty >= first_dirty) {
        for (int row = first_dirty; row <= last_dirty; ++row) {
            uint16_t *dst = pixels + (inset + row) * side + inset;
            const uint16_t *src = frame + row * EMOTE_SIDE;
            const uint16_t *bg = backdrop + row * EMOTE_SIDE;
            for (int col = 0; col < EMOTE_SIDE; ++col) {
                // Transparent EAF pixels leave the GFX display clear (0).
                const uint16_t color = src[col] ? src[col] : bg[col];
                if (dst[col] == color) continue;
                dst[col] = color;
                if (row < top) top = row;
                bottom = row;
                if (col < left) left = col;
                if (col > right) right = col;
            }
        }
        first_dirty = EMOTE_SIDE;
        last_dirty = -1;
    }
    gfx_emote_unlock(gfx);
    if (bottom >= top) {
        lv_area_t box;
        lv_obj_get_coords(canvas, &box);
        box.x2 = box.x1 + inset + right;
        box.x1 += inset + left;
        box.y2 = box.y1 + inset + bottom;
        box.y1 += inset + top;
        lv_obj_invalidate_area(canvas, &box);
    }
}
