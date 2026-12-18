/*
 * SPDX-FileCopyrightText: 2026 Waveshare
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <algorithm>
#include <cstdio>
#include <cstring>
#include "esp_jpeg_dec.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "app_fonts.h"
#include "now_playing_view.hpp"
// lv_image_cache_drop() is only declared in the private header in LVGL 9.5
#if __has_include("lvgl_private.h")
#   include "lvgl_private.h"
#else
#   include "src/lvgl_private.h"
#endif

static const char *TAG = "now_playing";

static constexpr int COVER_SIZE = 176; // Multiple of 8 for the JPEG scaler
static constexpr uint32_t DEFAULT_ACCENT = 0x63D4EF;
static constexpr uint32_t TEXT_DIM = 0xA6AEC1;
static constexpr int TEXT_WIDTH = 436;
static constexpr int METER_PITCH = 10;
static constexpr int METER_HALF_HEIGHT = 40;
static constexpr int METER_BAR_WIDTH = 6;

static lv_obj_t *create_plain(lv_obj_t *parent)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    return obj;
}

static lv_obj_t *create_label(lv_obj_t *parent, const lv_font_t *font, lv_align_t align, int x, int y)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, "");
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(label, lv_color_hex(TEXT_DIM), LV_PART_MAIN);
    lv_obj_align(label, align, x, y);
    return label;
}

// A static record for tracks without embedded art. Draw it directly on the
// cover, keeping the JPEG buffers free and the animated traces outside it.
static void draw_record(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t bounds;
    lv_obj_get_coords(lv_event_get_target_obj(e), &bounds);
    const int cx = bounds.x1 + COVER_SIZE / 2;
    const int cy = bounds.y1 + COVER_SIZE / 2;
    auto disc = [&](int r, uint32_t color) {
        lv_draw_fill_dsc_t d;
        lv_draw_fill_dsc_init(&d);
        d.radius = LV_RADIUS_CIRCLE;
        d.color = lv_color_hex(color);
        const lv_area_t area = {cx - r, cy - r, cx + r - 1, cy + r - 1};
        lv_draw_fill(layer, &d, &area);
    };
    disc(76, 0x0B0D1C);
    lv_draw_arc_dsc_t groove;
    lv_draw_arc_dsc_init(&groove);
    groove.center = {cx, cy};
    groove.width = 1;
    groove.start_angle = 0;
    groove.end_angle = 360;
    groove.color = lv_color_hex(0x292C47);
    for (int radius = 36; radius < 75; radius += 6) {
        groove.radius = radius;
        lv_draw_arc(layer, &groove);
    }
    groove.color = lv_color_hex(0x424769);
    groove.radius = 72;
    groove.width = 38;
    for (int angle : {32, 212}) {
        groove.start_angle = angle;
        groove.end_angle = angle + 18;
        groove.opa = LV_OPA_40;
        lv_draw_arc(layer, &groove);
        groove.start_angle = angle + 23;
        groove.end_angle = angle + 28;
        groove.opa = LV_OPA_60;
        lv_draw_arc(layer, &groove);
    }
    disc(30, DEFAULT_ACCENT);
    disc(22, 0x38B2D3);
    disc(8, 0x0B0D1C);
    disc(4, 0xE0F7FF);
}

NowPlayingView::~NowPlayingView()
{
    destroy();
}

lv_obj_t *NowPlayingView::createButton(lv_obj_t *parent, const char *symbol, int size, Action action,
                                       const lv_font_t *font)
{
    lv_obj_t *btn = lv_button_create(parent);
    lv_obj_set_size(btn, size, size);
    lv_obj_set_style_radius(btn, 22, LV_PART_MAIN);
    lv_obj_set_style_pad_all(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_shadow_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, LV_PART_MAIN);
    lv_obj_set_style_bg_color(btn, lv_color_hex(0x2A2B36), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_set_user_data(btn, reinterpret_cast<void *>(static_cast<uintptr_t>(action)));
    lv_obj_add_event_cb(btn, action_event_cb, LV_EVENT_CLICKED, this);
    lv_obj_t *icon = lv_label_create(btn);
    lv_label_set_text(icon, symbol);
    lv_obj_set_style_text_font(icon, font, LV_PART_MAIN);
    lv_obj_set_style_text_color(icon, lv_color_white(), LV_PART_MAIN);
    lv_obj_center(icon);
    return btn;
}

void NowPlayingView::create(lv_obj_t *parent, ActionHandler handler, int volume)
{
    _handler = std::move(handler);
    _playing = false;

    _root = create_plain(parent);
    lv_obj_set_size(_root, lv_pct(100), lv_pct(100));

    // A stationary, square cover avoids continuous image rotation and QSPI redraws.
    lv_obj_t *frame = create_plain(_root);
    lv_obj_set_size(frame, COVER_SIZE, COVER_SIZE);
    lv_obj_align(frame, LV_ALIGN_TOP_MID, 0, 20);
    lv_obj_set_style_radius(frame, 24, LV_PART_MAIN);
    lv_obj_set_style_clip_corner(frame, true, LV_PART_MAIN);
    lv_obj_set_style_bg_color(frame, lv_color_hex(0x192A42), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(frame, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_flag(frame, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_user_data(frame, reinterpret_cast<void *>(static_cast<uintptr_t>(Action::PLAY_PAUSE)));
    lv_obj_add_event_cb(frame, action_event_cb, LV_EVENT_CLICKED, this);

    _placeholder = create_plain(frame);
    lv_obj_set_size(_placeholder, COVER_SIZE, COVER_SIZE);
    lv_obj_set_style_bg_color(_placeholder, lv_color_hex(0x334D91), LV_PART_MAIN);
    lv_obj_set_style_bg_grad_color(_placeholder, lv_color_hex(0x212A49), LV_PART_MAIN);
    lv_obj_set_style_bg_grad_dir(_placeholder, LV_GRAD_DIR_VER, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_placeholder, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_add_event_cb(_placeholder, draw_record, LV_EVENT_DRAW_MAIN, nullptr);

    _cover_img = lv_image_create(frame);
    lv_obj_center(_cover_img);
    lv_obj_add_flag(_cover_img, LV_OBJ_FLAG_HIDDEN);

    _title_label = create_label(_root, app_font_text_30(), LV_ALIGN_CENTER, 0, -16);
    _subtitle_label = create_label(_root, app_font_text_20(), LV_ALIGN_CENTER, 0, 24);
    lv_obj_set_style_text_color(_title_label, lv_color_white(), LV_PART_MAIN);
    for (lv_obj_t *line : {_title_label, _subtitle_label}) {
        lv_obj_set_width(line, TEXT_WIDTH);
        lv_obj_set_style_text_line_space(line, 0, LV_PART_MAIN);
        lv_obj_set_style_max_height(line, line == _title_label ? 50 : 25, LV_PART_MAIN);
        lv_label_set_long_mode(line, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(line, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    }

    _source = create_label(_root, &lv_font_montserrat_16, LV_ALIGN_TOP_MID, -162, 28);
    _state = create_label(_root, &lv_font_montserrat_16, LV_ALIGN_TOP_MID, 162, 28);
    setSource(false);
    lv_label_set_text_static(_state, "Paused");
    memset(_levels, 0, sizeof(_levels));
    for (int i = 0; i < 2; ++i) {
        auto *meter = _meters[i] = create_plain(_root);
        lv_obj_set_size(meter, METER_PITCH * METER_BARS, 2 * METER_HALF_HEIGHT);
        lv_obj_align(meter, LV_ALIGN_TOP_MID, i ? 162 : -162, 68);
        lv_obj_add_event_cb(meter, draw_meter_cb, LV_EVENT_DRAW_MAIN, this);
    }

    // The file decoder reports position but does not seek. Only volume has a slider.
    _elapsed_label = create_label(_root, &lv_font_montserrat_16, LV_ALIGN_LEFT_MID, 24, 55);
    _duration_label = create_label(_root, &lv_font_montserrat_16, LV_ALIGN_RIGHT_MID, -24, 55);
    _progress = lv_bar_create(_root);
    lv_obj_set_size(_progress, 272, 6);
    lv_obj_align(_progress, LV_ALIGN_CENTER, 0, 55);
    lv_obj_set_style_bg_color(_progress, lv_color_hex(0x303447), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_progress, LV_OPA_COVER, LV_PART_MAIN);
    lv_bar_set_range(_progress, 0, 272);

    lv_obj_t *controls = create_plain(_root);
    lv_obj_set_size(controls, 432, 80);
    lv_obj_set_flex_flow(controls, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(controls, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_align(controls, LV_ALIGN_CENTER, 0, 116);

    createButton(controls, LV_SYMBOL_LIST, 60, Action::LIST, &lv_font_montserrat_24);
    createButton(controls, LV_SYMBOL_PREV, 64, Action::PREV, &lv_font_montserrat_30);
    _play_btn = createButton(controls, LV_SYMBOL_PLAY, 76, Action::PLAY_PAUSE, &lv_font_montserrat_30);
    lv_obj_set_style_bg_opa(_play_btn, LV_OPA_COVER, LV_PART_MAIN);
    _play_icon = lv_obj_get_child(_play_btn, 0);
    createButton(controls, LV_SYMBOL_NEXT, 64, Action::NEXT, &lv_font_montserrat_30);
    lv_obj_t *mode = createButton(controls, LV_SYMBOL_LOOP, 60, Action::MODE, &lv_font_montserrat_24);
    _mode_icon = lv_obj_get_child(mode, 0);

    // Keep the entire finger target above the bottom 20 px navigation gesture.
    lv_obj_t *speaker = create_label(_root, &lv_font_montserrat_22, LV_ALIGN_LEFT_MID, 36, 190);
    lv_label_set_text(speaker, LV_SYMBOL_VOLUME_MAX);
    _volume_label = create_label(_root, &lv_font_montserrat_20, LV_ALIGN_RIGHT_MID, -36, 190);
    _volume_slider = lv_slider_create(_root);
    lv_obj_set_size(_volume_slider, 300, 10);
    lv_obj_align(_volume_slider, LV_ALIGN_CENTER, 0, 190);
    lv_obj_set_ext_click_area(_volume_slider, 19);
    lv_slider_set_range(_volume_slider, 0, 95);
    lv_obj_set_style_bg_color(_volume_slider, lv_color_hex(0x303447), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_volume_slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_bg_color(_volume_slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_pad_all(_volume_slider, 9, LV_PART_KNOB);
    lv_obj_set_user_data(_volume_slider, reinterpret_cast<void *>(static_cast<uintptr_t>(Action::VOLUME)));
    lv_obj_add_event_cb(_volume_slider, action_event_cb, LV_EVENT_VALUE_CHANGED, this);
    setVolume(volume);
    setAccent(lv_color_hex(DEFAULT_ACCENT));
}

void NowPlayingView::destroy()
{
    if (_cover_img) {
        lv_image_set_src(_cover_img, nullptr);
    }
    releaseCoverBuffer(0);
    releaseCoverBuffer(1);
    _source = _state = _meters[0] = _meters[1] = nullptr;
    _root = _progress = _volume_slider = _volume_label = _cover_img = _placeholder = nullptr;
    _title_label = _subtitle_label = _elapsed_label = _duration_label = _play_btn = _play_icon = _mode_icon = nullptr;
}

void NowPlayingView::setTitle(const char *text)
{
    // Long lyric lines get two smaller rows. An endless marquee would
    // invalidate this entire strip every frame, even while paused.
    if (strcmp(lv_label_get_text(_title_label), text) != 0) {
        lv_point_t size;
        const auto *large = app_font_text_30();
        lv_text_get_size(&size, text, large, 0, 0, TEXT_WIDTH, LV_TEXT_FLAG_NONE);
        const auto *font = size.y > lv_font_get_line_height(large) ? app_font_text_20() : large;
        if (lv_obj_get_style_text_font(_title_label, LV_PART_MAIN) != font) {
            lv_obj_set_style_text_font(_title_label, font, LV_PART_MAIN);
        }
        lv_label_set_text(_title_label, text);
    }
}

void NowPlayingView::setSubtitle(const char *text)
{
    if (strcmp(lv_label_get_text(_subtitle_label), text) != 0) {
        lv_label_set_text(_subtitle_label, text);
    }
}

static void set_time_label(lv_obj_t *label, uint32_t ms, bool known = true)
{
    char text[12] = "--:--";
    if (known) {
        const uint32_t s = ms / 1000;
        snprintf(text, sizeof(text), "%u:%02u", (unsigned)(s / 60), (unsigned)(s % 60));
    }
    if (strcmp(lv_label_get_text(label), text) != 0) {
        lv_label_set_text(label, text);
    }
}

void NowPlayingView::setTime(uint32_t position_ms, uint32_t duration_ms)
{
    set_time_label(_elapsed_label, position_ms);
    set_time_label(_duration_label, duration_ms, duration_ms > 0);
    const int progress = duration_ms ? std::min<uint64_t>(272, (uint64_t)position_ms * 272 / duration_ms) : 0;
    if (progress != lv_bar_get_value(_progress)) {
        lv_bar_set_value(_progress, progress, LV_ANIM_OFF);
    }
}

void NowPlayingView::setPlaying(bool playing)
{
    if (playing != _playing) {
        _playing = playing;
        lv_label_set_text_static(_play_icon, playing ? LV_SYMBOL_PAUSE : LV_SYMBOL_PLAY);
        lv_label_set_text_static(_state, playing ? "Playing" : "Paused");
        lv_obj_set_style_text_color(_state, playing ? _accent : lv_color_hex(TEXT_DIM), LV_PART_MAIN);
        if (!playing) {
            setLevel(0);
        }
    }
}

void NowPlayingView::setSource(bool sd)
{
    lv_label_set_text_static(_source, sd ? LV_SYMBOL_SD_CARD "  microSD" : LV_SYMBOL_DRIVE "  Built-in");
}

void NowPlayingView::setLevel(uint8_t level)
{
    // Quantize to screen pixels. Update only the bounding box of changed
    // samples in each of the two mirrored traces, including falling edges.
    const uint8_t newest = std::min<int>(level, 100) / 5;
    int first = METER_BARS;
    int last = -1;
    int height = 0;
    for (int i = METER_BARS - 1; i >= 0; --i) {
        const uint8_t next = _playing ? (i ? _levels[i - 1] : newest) : 0;
        if (_levels[i] != next) {
            first = i;
            last = std::max(last, i);
            height = std::max(height, 2 * std::max(next, _levels[i]));
            _levels[i] = next;
        }
    }
    if (last < first) {
        return;
    }
    for (auto *meter : _meters) {
        const bool left = meter == _meters[0];
        lv_area_t area;
        lv_obj_get_coords(meter, &area);
        area.x1 += METER_PITCH * (left ? METER_BARS - 1 - last : first);
        area.x2 -= METER_PITCH * (left ? first : METER_BARS - 1 - last);
        area.y1 += METER_HALF_HEIGHT - height;
        area.y2 -= METER_HALF_HEIGHT - height;
        lv_obj_invalidate_area(meter, &area);
    }
}

void NowPlayingView::draw_meter_cb(lv_event_t *e)
{
    const auto *view = static_cast<NowPlayingView *>(lv_event_get_user_data(e));
    lv_obj_t *meter = lv_event_get_target_obj(e);
    lv_area_t area;
    lv_obj_get_coords(meter, &area);
    lv_draw_fill_dsc_t bar;
    lv_draw_fill_dsc_init(&bar);
    bar.radius = METER_BAR_WIDTH / 2;
    const int mid = area.y1 + METER_HALF_HEIGHT;
    for (int i = 0; i < METER_BARS; ++i) {
        const int col = meter == view->_meters[0] ? METER_BARS - 1 - i : i;
        const int x = area.x1 + col * METER_PITCH + (METER_PITCH - METER_BAR_WIDTH) / 2;
        const int half = std::max(2, 2 * view->_levels[i]);
        const lv_area_t rect = {x, mid - half, x + METER_BAR_WIDTH - 1, mid + half - 1};
        bar.color = view->_levels[i] ? lv_color_darken(view->_accent, i * 15) : lv_color_hex(0x393D53);
        lv_draw_fill(lv_event_get_layer(e), &bar, &rect);
    }
}

void NowPlayingView::setModeSymbol(const char *symbol)
{
    if (_mode_icon) {
        lv_label_set_text(_mode_icon, symbol);
    }
}

void NowPlayingView::setVolume(int value)
{
    lv_slider_set_value(_volume_slider, value, LV_ANIM_OFF);
    lv_label_set_text_fmt(_volume_label, "%d", volume());
}

int NowPlayingView::volume() const
{
    return lv_slider_get_value(_volume_slider);
}

void NowPlayingView::setAccent(lv_color_t color)
{
    _accent = color;
    if (_playing) {
        lv_obj_set_style_text_color(_state, color, LV_PART_MAIN);
    }
    for (auto *meter : _meters) {
        lv_obj_invalidate(meter);
    }
    lv_obj_set_style_bg_color(_progress, color, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(_volume_slider, color, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(_play_btn, color, LV_PART_MAIN);
    lv_obj_set_style_text_color(_play_icon, lv_color_luminance(color) > 140 ? lv_color_black() : lv_color_white(), LV_PART_MAIN);
}

void NowPlayingView::releaseCoverBuffer(int index)
{
    if (_cover_pixels[index]) {
        lv_image_cache_drop(&_cover_dsc[index]);
        heap_caps_free(_cover_pixels[index]);
        _cover_pixels[index] = nullptr;
    }
    memset(&_cover_dsc[index], 0, sizeof(_cover_dsc[index]));
}

void NowPlayingView::clearCover()
{
    lv_image_set_src(_cover_img, nullptr);
    lv_obj_add_flag(_cover_img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_remove_flag(_placeholder, LV_OBJ_FLAG_HIDDEN);
    releaseCoverBuffer(0);
    releaseCoverBuffer(1);
    setAccent(lv_color_hex(DEFAULT_ACCENT));
}

// Decodes a JPEG to RGB565 at the cover size into one of the two buffers
bool NowPlayingView::decodeCover(const uint8_t *jpeg, size_t len, int index)
{
    jpeg_dec_config_t config = DEFAULT_JPEG_DEC_CONFIG();
    config.output_type = JPEG_PIXEL_FORMAT_RGB565_LE;
    jpeg_dec_handle_t dec = nullptr;
    jpeg_dec_io_t io = {};
    jpeg_dec_header_info_t header = {};
    int out_len = 0;
    bool ok = false;

    io.inbuf = const_cast<uint8_t *>(jpeg);
    io.inbuf_len = (int)len;
    if (jpeg_dec_open(&config, &dec) != JPEG_ERR_OK || jpeg_dec_parse_header(dec, &io, &header) != JPEG_ERR_OK) {
        if (dec) {
            jpeg_dec_close(dec);
        }
        return false;
    }
    jpeg_dec_close(dec);
    dec = nullptr;

    // Fit non-square artwork without stretching it to a square. The decoder
    // accepts multiples of eight and scales down by at most a factor of eight.
    const int side = std::max(header.width, header.height);
    if (!header.width || !header.height || side > COVER_SIZE * 8) {
        return false;
    }
    if (side > COVER_SIZE) {
        const auto fit = [side](int n) {
            return 8 * std::min(n / 8, (n * (COVER_SIZE / 8) + side / 2) / side);
        };
        config.scale.width = fit(header.width);
        config.scale.height = fit(header.height);
        if (!config.scale.width || !config.scale.height) {
            return false;
        }
    }
    io = {};
    io.inbuf = const_cast<uint8_t *>(jpeg);
    io.inbuf_len = (int)len;
    uint8_t *pixels = nullptr;
    if (jpeg_dec_open(&config, &dec) == JPEG_ERR_OK && jpeg_dec_parse_header(dec, &io, &header) == JPEG_ERR_OK &&
            jpeg_dec_get_outbuf_len(dec, &out_len) == JPEG_ERR_OK &&
            out_len > 0 && out_len <= COVER_SIZE * COVER_SIZE * 2) {
        pixels = (uint8_t *)heap_caps_aligned_alloc(16, out_len, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        io.outbuf = pixels;
        ok = pixels && jpeg_dec_process(dec, &io) == JPEG_ERR_OK;
    }
    if (dec) {
        jpeg_dec_close(dec);
    }
    const int w = config.scale.width ? config.scale.width : header.width;
    const int h = config.scale.height ? config.scale.height : header.height;
    if (!ok || w <= 0 || h <= 0 || out_len < w * h * 2) {
        if (pixels) {
            heap_caps_free(pixels);
        }
        return false;
    }

    releaseCoverBuffer(index);
    _cover_pixels[index] = pixels;
    lv_image_dsc_t &dsc = _cover_dsc[index];
    dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    dsc.header.w = w;
    dsc.header.h = h;
    dsc.header.stride = w * 2;
    dsc.data_size = w * h * 2;
    dsc.data = pixels;
    return true;
}

bool NowPlayingView::setCoverJpeg(const uint8_t *jpeg, size_t len)
{
    const int next = _cover_index ^ 1;
    if (!jpeg || !len || !decodeCover(jpeg, len, next)) {
        ESP_LOGW(TAG, "Cover decode failed");
        return false;
    }

    const lv_image_dsc_t &dsc = _cover_dsc[next];
    const int w = dsc.header.w;
    const int h = dsc.header.h;
    lv_image_set_src(_cover_img, &dsc);
    lv_image_set_pivot(_cover_img, w / 2, h / 2);
    lv_image_set_scale(_cover_img, 256 * COVER_SIZE / std::max(w, h));
    lv_obj_center(_cover_img);
    lv_obj_remove_flag(_cover_img, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(_placeholder, LV_OBJ_FLAG_HIDDEN);
    releaseCoverBuffer(_cover_index);
    _cover_index = next;

    // Average color, brightened, keeps the controls in tune with the cover
    const uint16_t *px = (const uint16_t *)dsc.data;
    uint32_t r = 0, g = 0, b = 0, n = 0;
    for (int i = 0; i < w * h; i += 7, n++) {
        r += (px[i] >> 11) & 0x1F;
        g += (px[i] >> 5) & 0x3F;
        b += px[i] & 0x1F;
    }
    lv_color_t avg = lv_color_make((r / n) << 3, (g / n) << 2, (b / n) << 3);
    lv_color_hsv_t hsv = lv_color_to_hsv(avg);
    hsv.s = std::max<uint8_t>(hsv.s, 55);
    hsv.v = std::max<uint8_t>(hsv.v, 85);
    setAccent(lv_color_hsv_to_rgb(hsv.h, hsv.s, hsv.v));
    ESP_LOGI(TAG, "Cover %dx%d", w, h);
    return true;
}

void NowPlayingView::action_event_cb(lv_event_t *e)
{
    NowPlayingView *view = static_cast<NowPlayingView *>(lv_event_get_user_data(e));
    lv_obj_t *target = static_cast<lv_obj_t *>(lv_event_get_current_target(e));
    const Action action = static_cast<Action>(reinterpret_cast<uintptr_t>(lv_obj_get_user_data(target)));
    if (view && view->_handler) {
        view->_handler(action);
    }
}
