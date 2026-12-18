/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 * SPDX-License-Identifier: Apache-2.0
 */
#pragma once

#include "sdmmc_cmd.h"

typedef enum {
    MSC_WAITING,
    MSC_CONNECTED,
    MSC_EJECTED,
    MSC_IO_ERROR,
} msc_status_t;

void msc_set_card(sdmmc_card_t *card);
msc_status_t msc_status(void);
bool msc_idle(void);
