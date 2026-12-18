/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#define CFG_TUSB_OS                OPT_OS_FREERTOS
#define CFG_TUSB_OS_INC_PATH       freertos/
#define CFG_TUSB_DEBUG             0
#define CFG_TUSB_RHPORT0_MODE      (OPT_MODE_DEVICE | OPT_MODE_FULL_SPEED)
#define CFG_TUSB_MEM_ALIGN         __attribute__((aligned(4)))
#define CFG_TUD_ENDPOINT0_SIZE     64
#define CFG_TUD_MSC                1
#define CFG_TUD_MSC_EP_BUFSIZE     4096
