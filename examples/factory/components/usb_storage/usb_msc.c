/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tusb.h"
#include "usb_msc.h"

// Only the task running tud_task_ext accesses this state. All transfers are
// synchronous, so a successful WRITE(10) means the card accepted the data.
static sdmmc_card_t *s_card;
static char s_serial[13];
static bool s_ejected;
static bool s_error;
static TickType_t s_last_transfer;

void msc_set_card(sdmmc_card_t *card)
{
    s_card = card;
    snprintf(s_serial, sizeof(s_serial), "0216%08X", (unsigned)card->cid.serial);
}

msc_status_t msc_status(void)
{
    if (s_error) {
        return MSC_IO_ERROR;
    }
    if (s_ejected) {
        return MSC_EJECTED;
    }
    return tud_mounted() ? MSC_CONNECTED : MSC_WAITING;
}

bool msc_idle(void)
{
    return (xTaskGetTickCount() - s_last_transfer) >= pdMS_TO_TICKS(1500);
}

uint8_t const *tud_descriptor_device_cb(void)
{
    // The same MSC-only VID/PID pair used by the ESP-IDF TinyUSB example.
    static const tusb_desc_device_t device = {
        .bLength = sizeof(tusb_desc_device_t),
        .bDescriptorType = TUSB_DESC_DEVICE,
        .bcdUSB = 0x0200,
        .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
        .idVendor = 0x303A,
        .idProduct = 0x4002,
        .bcdDevice = 0x0100,
        .iManufacturer = 1,
        .iProduct = 2,
        .iSerialNumber = 3,
        .bNumConfigurations = 1,
    };
    return (const uint8_t *)&device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index)
{
    static const uint8_t config[] = {
        TUD_CONFIG_DESCRIPTOR(1, 1, 0, TUD_CONFIG_DESC_LEN + TUD_MSC_DESC_LEN, 0, 500),
        TUD_MSC_DESCRIPTOR(0, 0, 0x01, 0x81, 64),
    };
    return index == 0 ? config : NULL;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    static const uint16_t language[] = {(TUSB_DESC_STRING << 8) | 4, 0x0409};
    static const char *const names[] = {NULL, "Waveshare", "ESP32-S3 microSD", s_serial};
    static uint16_t text[32];
    if (index == 0) {
        return language;
    }
    if (index >= sizeof(names) / sizeof(names[0])) {
        return NULL;
    }
    size_t n = strnlen(names[index], sizeof(text) / sizeof(text[0]) - 1);
    text[0] = (TUSB_DESC_STRING << 8) | ((n + 1) * 2);
    for (size_t i = 0; i < n; ++i) {
        text[i + 1] = names[index][i];
    }
    return text;
}

void tud_msc_inquiry_cb(uint8_t lun, uint8_t vendor[8], uint8_t product[16], uint8_t rev[4])
{
    (void)lun;
    memcpy(vendor, "WAVESHAR", 8);
    memcpy(product, "ESP32-S3 microSD", 16);
    memcpy(rev, "1.00", 4);
}

bool tud_msc_test_unit_ready_cb(uint8_t lun)
{
    if (lun || s_ejected || s_error) {
        tud_msc_set_sense(lun, SCSI_SENSE_NOT_READY, 0x3A, 0);
        return false;
    }
    return true;
}

void tud_msc_capacity_cb(uint8_t lun, uint32_t *block_count, uint16_t *block_size)
{
    *block_count = tud_msc_test_unit_ready_cb(lun) ? s_card->csd.capacity : 0;
    *block_size = s_card->csd.sector_size;
}

bool tud_msc_start_stop_cb(uint8_t lun, uint8_t power, bool start, bool load_eject)
{
    (void)power;
    if (load_eject && !start) {
        // Once ejected, keep the card offline even if the host polls again.
        s_ejected = true;
        return true;
    }
    return tud_msc_test_unit_ready_cb(lun);
}

static int32_t transfer(uint8_t lun, uint32_t lba, uint32_t offset, void *data, uint32_t size, bool write)
{
    if (!tud_msc_test_unit_ready_cb(lun)) {
        return -1;
    }
    const uint32_t sector = s_card->csd.sector_size;
    const uint32_t capacity = s_card->csd.capacity;
    const uint32_t count = size / sector;
    if (offset || size % sector || !count || lba >= capacity || count > capacity - lba) {
        tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x21, 0);
        return -1;
    }
    esp_err_t result = write ? sdmmc_write_sectors(s_card, data, lba, count)
                             : sdmmc_read_sectors(s_card, data, lba, count);
    s_last_transfer = xTaskGetTickCount();
    if (result != ESP_OK) {
        s_error = true;
        tud_msc_set_sense(lun, SCSI_SENSE_MEDIUM_ERROR, write ? 0x0C : 0x11, 0);
        return -1;
    }
    return (int32_t)size;
}

int32_t tud_msc_read10_cb(uint8_t lun, uint32_t lba, uint32_t offset, void *data, uint32_t size)
{
    return transfer(lun, lba, offset, data, size, false);
}

int32_t tud_msc_write10_cb(uint8_t lun, uint32_t lba, uint32_t offset, uint8_t *data, uint32_t size)
{
    return transfer(lun, lba, offset, data, size, true);
}

int32_t tud_msc_scsi_cb(uint8_t lun, uint8_t const cmd[16], void *data, uint16_t size)
{
    (void)data;
    (void)size;
    if (cmd[0] == 0x35) { // SYNCHRONIZE CACHE (10)
        return tud_msc_test_unit_ready_cb(lun) ? 0 : -1;
    }
    tud_msc_set_sense(lun, SCSI_SENSE_ILLEGAL_REQUEST, 0x20, 0);
    return -1;
}
