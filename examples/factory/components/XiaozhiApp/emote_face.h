// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { EMOTE_SIDE = 160 };

// All calls are made on the LVGL thread. The GFX worker never touches LVGL.
bool emote_face_play(const char *name);
void emote_face_stop(void);
void emote_face_set_backdrop(const uint16_t *pixels, int side);
void emote_face_present(lv_obj_t *canvas, uint16_t *pixels, int side);

#ifdef __cplusplus
}
#endif
