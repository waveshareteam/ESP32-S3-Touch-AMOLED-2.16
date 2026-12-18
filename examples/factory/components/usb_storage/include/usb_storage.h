/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Request one card reader session. Returns only on error, including a busy card. */
esp_err_t usb_storage_request(void);

/** Called once after the display starts, before any storage or console clients. */
bool usb_storage_boot(void);

#ifdef __cplusplus
}
#endif
