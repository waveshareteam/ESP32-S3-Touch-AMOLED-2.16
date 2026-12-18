#include "lvgl.h"
#include "esp_brookesia.hpp"
#include "esp_task.h"
#include "esp_heap_caps.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifdef ESP_UTILS_LOG_TAG
#   undef ESP_UTILS_LOG_TAG
#endif
#define ESP_UTILS_LOG_TAG "BS:SpecAnalyzer"
#include "esp_lib_utils.h"
#include "SpecAnalyzer.hpp"
#define APP_NAME "Spectrum"

using namespace esp_brookesia::gui;
using namespace esp_brookesia::systems;

LV_IMG_DECLARE(img_app_specanalyzer);

namespace {

constexpr uint32_t SPECTRUM_REFRESH_PERIOD_MS = 32;
constexpr uint32_t WORKER_JOIN_TIMEOUT_MS = 1500;
constexpr const char *STYLE_NAMES[] = {"Mic Test", "Bars", "Radial", "Halo"};
constexpr float PI = 3.14159265358979323846f;
constexpr uint32_t LABEL_UPDATE_MS = 200;
constexpr uint32_t NO_DATA_HOPS = 30;
constexpr int MIC_PANEL_TOP[] = {122, 290};
constexpr int MIC_PANEL_HEIGHT = 100;

constexpr int W = BSP_LCD_H_RES;
constexpr int H = BSP_LCD_V_RES;
constexpr uint32_t OPA_MAX = 32;

inline uint16_t blend565(uint16_t bg, uint16_t fg, uint32_t alpha)
{
    const uint32_t b = (bg | (static_cast<uint32_t>(bg) << 16)) & 0x07E0F81F;
    const uint32_t f = (fg | (static_cast<uint32_t>(fg) << 16)) & 0x07E0F81F;
    const uint32_t r = ((((f - b) * alpha) >> 5) + b) & 0x07E0F81F;
    return static_cast<uint16_t>(r | (r >> 16));
}

inline void plot(uint16_t *fb, int x, int y, uint16_t color, uint32_t alpha)
{
    uint16_t *pixel = fb + y * W + x;
    *pixel = alpha >= OPA_MAX ? color : blend565(*pixel, color, alpha);
}

inline void fill_span(uint16_t *fb, int y, int x1, int x2, uint16_t color)
{
    if (y < 0 || y >= H) {
        return;
    }
    x1 = std::max(x1, 0);
    x2 = std::min(x2, W - 1);
    uint16_t *pixel = fb + y * W + x1;
    for (int x = x1; x <= x2; ++x) {
        *pixel++ = color;
    }
}

void fill_rect(uint16_t *fb, int x1, int y1, int x2, int y2, uint16_t color)
{
    for (int y = std::max(y1, 0); y <= std::min(y2, H - 1); ++y) {
        fill_span(fb, y, x1, x2, color);
    }
}

void aa_disc(uint16_t *fb, float cx, float cy, float radius, uint16_t color)
{
    const float reach = radius + 0.5f;
    const float solid = fmaxf(0.0f, radius - 0.5f);
    for (int y = std::max(0, static_cast<int>(floorf(cy - reach)));
         y <= std::min(H - 1, static_cast<int>(ceilf(cy + reach))); ++y) {
        const float dy = y - cy;
        const float outer = sqrtf(fmaxf(0.0f, reach * reach - dy * dy));
        const float inner = fabsf(dy) < solid ? sqrtf(solid * solid - dy * dy) : -1.0f;
        int fill_left = W;
        int fill_right = -1;
        if (inner >= 0.0f) {
            fill_left = static_cast<int>(ceilf(cx - inner));
            fill_right = static_cast<int>(floorf(cx + inner));
            fill_span(fb, y, fill_left, fill_right, color);
        }
        for (int x = std::max(0, static_cast<int>(floorf(cx - outer)));
             x <= std::min(W - 1, static_cast<int>(ceilf(cx + outer))); ++x) {
            if (x >= fill_left && x <= fill_right) {
                x = fill_right;
                continue;
            }
            const float cover = reach - sqrtf((x - cx) * (x - cx) + dy * dy);
            if (cover > 0.0f) {
                plot(fb, x, y, color, static_cast<uint32_t>(fminf(cover, 1.0f) * OPA_MAX));
            }
        }
    }
}

void aa_line(uint16_t *fb, float x0, float y0, float x1, float y1, float width, uint16_t color)
{
    const float reach = width * 0.5f + 0.5f;
    const float reach2 = reach * reach;
    const float solid = fmaxf(0.0f, reach - 1.0f);
    const float solid2 = solid * solid;
    const float dx = x1 - x0;
    const float dy = y1 - y0;
    const float len2 = dx * dx + dy * dy;
    const float inv_len2 = len2 > 1e-6f ? 1.0f / len2 : 0.0f;
    const float len = sqrtf(len2);
    const float ux = len > 1e-3f ? dx / len : 1.0f;
    const float uy = len > 1e-3f ? dy / len : 0.0f;
    const float inv_uy = fabsf(uy) > 1e-3f ? 1.0f / fabsf(uy) : 0.0f;
    const int bx1 = std::max(0, static_cast<int>(floorf(fminf(x0, x1) - reach)));
    const int bx2 = std::min(W - 1, static_cast<int>(ceilf(fmaxf(x0, x1) + reach)));
    const int by1 = std::max(0, static_cast<int>(floorf(fminf(y0, y1) - reach)));
    const int by2 = std::min(H - 1, static_cast<int>(ceilf(fmaxf(y0, y1) + reach)));
    for (int y = by1; y <= by2; ++y) {
        const float ry = y - y0;
        int xs = bx1;
        int xe = bx2;
        if (inv_uy > 0.0f) {
            const float center = x0 + ry * ux / uy;
            const float half = reach * inv_uy;
            xs = std::max(xs, static_cast<int>(floorf(center - half)));
            xe = std::min(xe, static_cast<int>(ceilf(center + half)));
        }
        uint16_t *pixel = fb + y * W + xs;
        for (int x = xs; x <= xe; ++x, ++pixel) {
            const float rx = x - x0;
            const float t = fmaxf(0.0f, fminf(1.0f, (rx * dx + ry * dy) * inv_len2));
            const float ex = t * dx - rx;
            const float ey = t * dy - ry;
            const float distance2 = ex * ex + ey * ey;
            if (distance2 < reach2) {
                *pixel = distance2 <= solid2 ? color : blend565(*pixel, color,
                         static_cast<uint32_t>(fminf(reach - sqrtf(distance2), 1.0f) * OPA_MAX));
            }
        }
    }
}

} // namespace

namespace esp_brookesia::apps {

SpecAnalyzer *SpecAnalyzer::_instance = nullptr;

SpecAnalyzer *SpecAnalyzer::requestInstance(bool use_status_bar, bool use_navigation_bar)
{
    if (_instance == nullptr) {
        _instance = new SpecAnalyzer(use_status_bar, use_navigation_bar);
    }
    return _instance;
}

SpecAnalyzer::SpecAnalyzer(bool use_status_bar, bool use_navigation_bar) :
    App(APP_NAME, &img_app_specanalyzer, true, use_status_bar, use_navigation_bar),
    _canvas(nullptr),
    _style_label(nullptr),
    _mic_labels{},
    _page_dots{},
    _style(Style::MicTest),
    _timer(nullptr),
    _audio_task_handle(nullptr),
    _capture_requested(false),
    _worker_exit(false),
    _worker_stopped(true),
    _codec_released(true),
    _codec_release_result(ESP_OK),
    _audio_session_acquired(false),
    _capture_state(CaptureState::Idle),
    _draw_buf(nullptr)
{
    portMUX_INITIALIZE(&_spectrum_mux);

    // Both circular styles share the same angles. A radial spoke uses every
    // other direction, halfway between the even points of the halo.
    for (int i = 0; i < POINTS; ++i) {
        const float angle = i * 2.0f * PI / POINTS - PI / 2.0f;
        _directions[i] = {cosf(angle), sinf(angle)};
    }

    for (int band = 0; band < STRIPE_COUNT; ++band) {
        const uint16_t cyan_hue = static_cast<uint16_t>(190 + band * 140 / STRIPE_COUNT) % 360;
        _band_color[0][band] = lv_color_to_u16(lv_color_hsv_to_rgb(cyan_hue, 100, 100));
        _band_color[1][band] = lv_color_to_u16(lv_color_hsv_to_rgb(15 + band * 40 / STRIPE_COUNT, 100, 100));
        _band_dim[band] = lv_color_to_u16(lv_color_hsv_to_rgb(cyan_hue, 100, 55));
        _band_faint[band] = lv_color_to_u16(lv_color_hsv_to_rgb(cyan_hue, 100, 28));
    }
}

SpecAnalyzer::~SpecAnalyzer()
{
    const bool deinit_ok = deinit();
    if (!deinit_ok && !_worker_stopped.load()) {
        // This is a process-lifetime singleton, so destruction is exceptional.
        // Never free its storage while the worker can still dereference it and
        // never force-delete a task which may own an I2S/codec lock.
        ESP_UTILS_LOGE("Waiting for the audio worker before destroying the singleton");
        (void)stopAudioTask(portMAX_DELAY);
    }
    destroyUi();
    _instance = nullptr;
}

bool SpecAnalyzer::stopAudioTask(TickType_t timeout_ticks)
{
    _capture_requested.store(false);
    _worker_exit.store(true);

    TaskHandle_t task = _audio_task_handle.load();
    if (task == xTaskGetCurrentTaskHandle()) {
        ESP_UTILS_LOGE("Audio worker cannot join itself");
        return false;
    }
    if (task) {
        xTaskNotifyGive(task);
    }
    if (_worker_stopped.load()) {
        return true;
    }

    const TickType_t start_tick = xTaskGetTickCount();
    while (!_worker_stopped.load()) {
        if (timeout_ticks != portMAX_DELAY &&
            (xTaskGetTickCount() - start_tick) >= timeout_ticks) {
            ESP_UTILS_LOGE("Timed out waiting for the audio worker to exit");
            return false;
        }
        vTaskDelay(1);
    }
    return true;
}

bool SpecAnalyzer::releaseCodec(CaptureState success_state)
{
    esp_err_t result = ESP_OK;
    if (_audio_session_acquired.load()) {
        result = bsp_extra_codec_dev_stop();
        if (result == ESP_OK) {
            result = bsp_extra_audio_session_release(BSP_EXTRA_AUDIO_OWNER_SPEC_ANALYZER);
            if (result == ESP_OK) {
                _audio_session_acquired.store(false);
            }
        }
    }
    _codec_release_result.store(result);
    if (result == ESP_OK && !_audio_session_acquired.load()) {
        _codec_released.store(true);
        _capture_state.store(success_state);
        return true;
    }

    _capture_requested.store(false);
    _codec_released.store(false);
    _capture_state.store(CaptureState::Error);
    ESP_UTILS_LOGE("Release audio codec failed: %s", esp_err_to_name(result));
    return false;
}

void SpecAnalyzer::destroyUi(void)
{
    if (_timer) {
        lv_timer_del(_timer);
        _timer = nullptr;
    }
    for (auto &label : _mic_labels) {
        if (label) {
            lv_obj_del(label);
            label = nullptr;
        }
    }
    if (_style_label) {
        lv_obj_del(_style_label);
        _style_label = nullptr;
    }
    if (_page_dots[0]) {
        lv_obj_del(lv_obj_get_parent(_page_dots[0]));
    }
    std::memset(_page_dots, 0, sizeof(_page_dots));
    if (_canvas) {
        lv_obj_del(_canvas);
        _canvas = nullptr;
    }
    if (_draw_buf) {
        heap_caps_free(_draw_buf);
        _draw_buf = nullptr;
    }
}

bool SpecAnalyzer::ensureAudioTask(void)
{
    if (_audio_task_handle.load() != nullptr) {
        return !_worker_exit.load() && !_worker_stopped.load();
    }
    if (_worker_exit.load() || !_worker_stopped.load()) {
        return false;
    }

    TaskHandle_t task = nullptr;
    _worker_stopped.store(false);
    BaseType_t task_ret = xTaskCreatePinnedToCore(
        audio_fft_task,
        "audio_fft",
        8 * 1024,
        this,
        5,
        &task,
        PRO_CPU_NUM
    );
    if (task_ret != pdPASS) {
        _worker_stopped.store(true);
        ESP_UTILS_LOGE("Audio FFT task creation failed");
        return false;
    }

    _audio_task_handle.store(task);
    return true;
}

bool SpecAnalyzer::run(void)
{
    ESP_UTILS_LOGD("Run");

    if (_worker_exit.load() || !_codec_released.load() ||
        _codec_release_result.load() != ESP_OK) {
        ESP_UTILS_LOGE("Audio lifecycle is not ready for a new capture session");
        return false;
    }

    lv_obj_t *scr = lv_scr_act();
    lv_obj_set_style_bg_color(scr, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, LV_PART_MAIN);

    // Prefer PSRAM for the large canvas buffer and fall back to SRAM if PSRAM is exhausted.
    // LVGL 9's lv_color_t is RGB888, so an RGB565 canvas must explicitly use uint16_t pixels.
    constexpr size_t pixel_count = CANVAS_WIDTH * CANVAS_HEIGHT;
    constexpr size_t buf_size = pixel_count * sizeof(uint16_t);
    _draw_buf = static_cast<uint16_t *>(
        heap_caps_malloc(buf_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT)
    );

    if (!_draw_buf) {
        ESP_UTILS_LOGE("PSRAM allocation failed! Using fallback SRAM");
        _draw_buf = static_cast<uint16_t *>(heap_caps_malloc(buf_size, MALLOC_CAP_8BIT));
    }

    if (!_draw_buf) {
        ESP_UTILS_LOGE("Canvas buffer allocation failed!");
        return false;
    }
    // The GUI timer directly rasterizes into this RGB565 buffer. This avoids creating
    // hundreds of LVGL draw tasks per frame and waiting for them in the timer callback.
    _canvas = lv_canvas_create(lv_scr_act());
    if (!_canvas) {
        ESP_UTILS_LOGE("Canvas creation failed!");
        heap_caps_free(_draw_buf);
        _draw_buf = nullptr;
        return false;
    }
    lv_obj_set_size(_canvas, CANVAS_WIDTH, CANVAS_HEIGHT);
    lv_obj_align(_canvas, LV_ALIGN_CENTER, 0, 0);
    lv_canvas_set_buffer(_canvas, _draw_buf, CANVAS_WIDTH, CANVAS_HEIGHT, LV_COLOR_FORMAT_RGB565);
    lv_obj_add_flag(_canvas, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(_canvas, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_SCROLLABLE | LV_OBJ_FLAG_GESTURE_BUBBLE));
    lv_obj_add_event_cb(_canvas, canvas_event_cb, LV_EVENT_GESTURE, this);
    lv_obj_add_event_cb(_canvas, canvas_event_cb, LV_EVENT_SHORT_CLICKED, this);

    for (int channel = 0; channel < MIC_COUNT; ++channel) {
        _mic_labels[channel] = lv_label_create(scr);
        lv_obj_set_style_text_font(_mic_labels[channel], &lv_font_montserrat_20, LV_PART_MAIN);
        lv_obj_align(_mic_labels[channel], LV_ALIGN_TOP_MID, 0, MIC_PANEL_TOP[channel] - 34);
        lv_obj_add_flag(_mic_labels[channel], LV_OBJ_FLAG_HIDDEN);
    }

    _style_label = lv_label_create(scr);
    lv_obj_set_style_text_font(_style_label, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_color(_style_label, lv_color_white(), LV_PART_MAIN);
    lv_obj_set_style_bg_color(_style_label, lv_color_hex(0x182333), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(_style_label, LV_OPA_70, LV_PART_MAIN);
    lv_obj_set_style_radius(_style_label, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(_style_label, 16, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(_style_label, 6, LV_PART_MAIN);
    lv_obj_align(_style_label, LV_ALIGN_TOP_MID, 0, 24);

    lv_obj_t *dots = lv_obj_create(scr);
    lv_obj_remove_style_all(dots);
    lv_obj_set_size(dots, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(dots, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(dots, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(dots, 8, LV_PART_MAIN);
    lv_obj_remove_flag(dots, static_cast<lv_obj_flag_t>(LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_SCROLLABLE));
    lv_obj_align(dots, LV_ALIGN_BOTTOM_MID, 0, -32);
    for (int i = 0; i < static_cast<int>(Style::Max); ++i) {
        _page_dots[i] = lv_obj_create(dots);
        lv_obj_remove_style_all(_page_dots[i]);
        lv_obj_set_size(_page_dots[i], 8, 8);
        lv_obj_set_style_radius(_page_dots[i], LV_RADIUS_CIRCLE, LV_PART_MAIN);
        lv_obj_set_style_bg_color(_page_dots[i], lv_color_white(), LV_PART_MAIN);
        lv_obj_set_style_bg_opa(_page_dots[i], LV_OPA_40, LV_PART_MAIN);
        lv_obj_remove_flag(_page_dots[i], LV_OBJ_FLAG_CLICKABLE);
    }
    // dBFS silence is the floor, not zero (full scale).
    std::memset(_level, 0, sizeof(_level));
    for (int ch = 0; ch < MIC_COUNT; ++ch) {
        std::fill_n(_published_spectrum[ch], STRIPE_COUNT, -90.0f);
        _published_meter[ch] = {};
        _render_meter[ch] = {};
        _shown_rms_db[ch] = -90.0f;
    }
    setStyle(static_cast<int>(Style::MicTest));

    // At 24 kHz the FFT produces a frame every 43 ms. Interpolate on the
    // LVGL task between samples, publishing only pixels which actually moved.
    _timer = lv_timer_create(timer_cb, SPECTRUM_REFRESH_PERIOD_MS, this);
    if (!_timer) {
        ESP_UTILS_LOGE("Spectrum timer creation failed!");
        close();
        return false;
    }

    // DSP and codec setup can allocate memory, generate tables and reopen I2S.
    // Keep all of it off the LVGL event thread so opening the app remains responsive.
    if (!ensureAudioTask()) {
        close();
        return false;
    }
    _capture_state.store(CaptureState::Starting);
    _capture_requested.store(true);
    xTaskNotifyGive(_audio_task_handle.load());

    return true;
}

bool SpecAnalyzer::back(void)
{
    ESP_UTILS_LOGD("Back");
    notifyCoreClosed();
    return true;
}

bool SpecAnalyzer::close(void)
{
    ESP_UTILS_LOGD("Close");

    if (!pause()) {
        return false;
    }
    destroyUi();

    return true;
}

bool SpecAnalyzer::init()
{
    if (!_worker_stopped.load() || _audio_task_handle.load() != nullptr) {
        ESP_UTILS_LOGE("Cannot initialize while the previous audio worker is still active");
        return false;
    }
    if (!_codec_released.load() || _codec_release_result.load() != ESP_OK) {
        ESP_UTILS_LOGE("Cannot initialize because the previous codec release failed");
        return false;
    }

    _capture_requested.store(false);
    _worker_exit.store(false);
    _capture_state.store(CaptureState::Idle);
    return true;
}

bool SpecAnalyzer::deinit()
{
    ESP_UTILS_LOGD("Deinit");

    const bool close_ok = close();
    const bool worker_ok = stopAudioTask(pdMS_TO_TICKS(WORKER_JOIN_TIMEOUT_MS));

    // An uninstall must not leave LVGL resources pointing at this app even if
    // the codec reports a release failure. The worker never accesses the UI.
    destroyUi();

    const bool codec_ok = _codec_released.load() && _codec_release_result.load() == ESP_OK;
    if (!close_ok && worker_ok && codec_ok) {
        ESP_UTILS_LOGW("Initial close timed out, but deinit completed the codec hand-off");
    }
    return worker_ok && codec_ok;
}
bool SpecAnalyzer::pause()
{
    if (_timer) {
        lv_timer_pause(_timer);
    }

    _capture_requested.store(false);
    // Do not overwrite an Idle/Error hand-off that just arrived from core 0.
    CaptureState state = _capture_state.load();
    while (state == CaptureState::Starting || state == CaptureState::Running) {
        if (_capture_state.compare_exchange_weak(state, CaptureState::Stopping)) {
            break;
        }
    }

    TaskHandle_t task = _audio_task_handle.load();
    if (task) {
        xTaskNotifyGive(task);
    }

    // At 24 kHz each 256-frame chunk takes about 11 ms. Wait for the
    // worker to acknowledge both closing the codec and releasing ownership.
    auto codec_release_confirmed = [this]() {
        const CaptureState current_state = _capture_state.load();
        const bool terminal = current_state == CaptureState::Idle ||
                              current_state == CaptureState::Error;
        return terminal && _codec_released.load() &&
               _codec_release_result.load() == ESP_OK;
    };

    const TickType_t release_started = xTaskGetTickCount();
    bool stopped = codec_release_confirmed();
    while (!stopped &&
           xTaskGetTickCount() - release_started < pdMS_TO_TICKS(WORKER_JOIN_TIMEOUT_MS)) {
        vTaskDelay(pdMS_TO_TICKS(5));
        stopped = codec_release_confirmed();
    }

    if (!stopped) {
        ESP_UTILS_LOGE(
            "Microphone codec release was not acknowledged: %s",
            esp_err_to_name(_codec_release_result.load())
        );
        return false;
    }

    return true;
}

bool SpecAnalyzer::resume()
{
    if (_capture_requested.load()) {
        if (_worker_exit.load() || _worker_stopped.load() ||
            _audio_task_handle.load() == nullptr) {
            ESP_UTILS_LOGE("Capture is requested without a live audio worker");
            return false;
        }
        if (_timer) {
            lv_timer_resume(_timer);
        }
        return true;
    }

    if (_worker_exit.load() || !_codec_released.load() ||
        _codec_release_result.load() != ESP_OK) {
        ESP_UTILS_LOGE("Cannot resume before the previous codec release succeeds");
        return false;
    }

    if (!ensureAudioTask()) {
        return false;
    }

    _capture_state.store(CaptureState::Starting);
    _capture_requested.store(true);
    xTaskNotifyGive(_audio_task_handle.load());
    if (_timer) {
        lv_timer_resume(_timer);
    }
    return true;
}

void SpecAnalyzer::audio_fft_task(void *pvParameters)
{
    SpecAnalyzer *app = static_cast<SpecAnalyzer*>(pvParameters);
    constexpr size_t expected_bytes = N_SAMPLES * CAPTURE_CHANNELS * sizeof(int16_t);
    constexpr size_t read_frames = 256;
    constexpr size_t read_chunk_bytes = read_frames * CAPTURE_CHANNELS * sizeof(int16_t);
    constexpr size_t read_chunk_count = N_SAMPLES / read_frames;
    static_assert(N_SAMPLES % read_frames == 0, "FFT frame must contain whole I2S read chunks");
    constexpr size_t mic_channel_indices[MIC_COUNT] = {
        MIC1_CHANNEL_INDEX,
        MIC2_CHANNEL_INDEX,
    };
    bool dsp_ready = false;

    while (!app->_worker_exit.load()) {
        while (!app->_capture_requested.load() && !app->_worker_exit.load()) {
            const CaptureState state = app->_capture_state.load();
            if (state == CaptureState::Starting || state == CaptureState::Stopping) {
                app->_capture_state.store(CaptureState::Idle);
            }
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        }
        if (app->_worker_exit.load()) {
            break;
        }

        app->_capture_state.store(CaptureState::Starting);

        if (!dsp_ready) {
            // On ESP32-S3 a 1024-point table uses ESP-DSP's built-in table. Asking
            // for CONFIG_DSP_MAX_FFT_SIZE (4096 here) needlessly allocates and builds
            // a much larger table while the application is opening.
            esp_err_t ret = dsps_fft2r_init_fc32(nullptr, N_SAMPLES);
            if (ret != ESP_OK || dsps_fft_w_table_size < N_SAMPLES) {
                ESP_UTILS_LOGE(
                    "FFT init failed: ret=%s, table=%d",
                    esp_err_to_name(ret),
                    dsps_fft_w_table_size
                );
                app->_capture_requested.store(false);
                app->_codec_release_result.store(ESP_OK);
                app->_codec_released.store(true);
                app->_capture_state.store(CaptureState::Error);
                continue;
            }
            dsps_wind_hann_f32(app->_wind, N_SAMPLES);
            dsp_ready = true;
            ESP_UTILS_LOGI("1024-point FFT and Hann window initialized");
        }

        if (!app->_capture_requested.load()) {
            app->_capture_state.store(CaptureState::Idle);
            continue;
        }

        // From this point until releaseCodec() succeeds, pause/close must not
        // report that the shared codec is available to another application.
        app->_codec_released.store(false);
        app->_codec_release_result.store(ESP_ERR_INVALID_STATE);

        esp_err_t ret =
            bsp_extra_audio_session_acquire(BSP_EXTRA_AUDIO_OWNER_SPEC_ANALYZER);
        if (ret == ESP_OK) {
            app->_audio_session_acquired.store(true);
        }
        if (ret == ESP_OK) {
            ret = bsp_extra_codec_init();
        }
        if (ret == ESP_OK && app->_capture_requested.load()) {
            ret = bsp_extra_codec_set_voice_fs(
                CODEC_VOICE_SAMPLE_RATE,
                CODEC_DEFAULT_BIT_WIDTH,
                TDM_SLOT_COUNT,
                CAPTURE_TDM_SLOT_MASK,
                MIC_GAIN_MASK
            );
        }

        if (ret != ESP_OK) {
            ESP_UTILS_LOGE("Configure dual TDM microphone capture failed: %s", esp_err_to_name(ret));
            app->_capture_requested.store(false);
            (void)app->releaseCodec(CaptureState::Error);
            continue;
        }

        if (!app->_capture_requested.load()) {
            (void)app->releaseCodec(CaptureState::Idle);
            continue;
        }

        Meter meters[MIC_COUNT] = {};
        bool first_frame = true;

        app->_capture_state.store(CaptureState::Running);
        bool capture_failed = false;

        while (app->_capture_requested.load() && !app->_worker_exit.load()) {
            size_t bytes_read = 0;
            bool frame_read_failed = false;
            for (size_t chunk = 0; chunk < read_chunk_count; ++chunk) {
                size_t chunk_bytes_read = 0;
                ret = bsp_extra_i2s_read(
                    app->_raw_data + chunk * read_frames * CAPTURE_CHANNELS,
                    read_chunk_bytes,
                    &chunk_bytes_read,
                    portMAX_DELAY
                );
                bytes_read += chunk_bytes_read;

                // Allow a pause as soon as this chunk has arrived.
                if (!app->_capture_requested.load() || app->_worker_exit.load()) {
                    break;
                }
                if (ret != ESP_OK || chunk_bytes_read < read_chunk_bytes) {
                    if (ret == ESP_ERR_INVALID_STATE) {
                        ESP_UTILS_LOGW("I2S recorder became unavailable");
                        capture_failed = true;
                    } else {
                        ESP_UTILS_LOGW(
                            "I2S read error: %s, bytes: %u",
                            esp_err_to_name(ret),
                            static_cast<unsigned>(chunk_bytes_read)
                        );
                    }
                    frame_read_failed = true;
                    break;
                }
            }

            if (!app->_capture_requested.load() || app->_worker_exit.load()) {
                break;
            }
            if (capture_failed) {
                break;
            }
            if (frame_read_failed || bytes_read < expected_bytes) {
                vTaskDelay(pdMS_TO_TICKS(20));
                continue;
            }

            for (int ch = 0; ch < MIC_COUNT; ++ch) {
                float sum_squares = 0.0f;
                int max_abs = 0;
                for (int i = 0; i < N_SAMPLES; ++i) {
                    const int16_t sample = app->_raw_data[i * CAPTURE_CHANNELS + mic_channel_indices[ch]];
                    sum_squares += static_cast<float>(sample) * sample;
                    max_abs = std::max(max_abs, std::abs(static_cast<int>(sample)));
                    app->_fft_buffer[2 * i] = (sample / 32768.0f) * app->_wind[i];
                    app->_fft_buffer[2 * i + 1] = 0.0f;
                }
                auto &meter = meters[ch];
                meter.rms_db = 20.0f * log10f(sqrtf(sum_squares / N_SAMPLES) / 32768.0f + 1e-9f);
                meter.peak_dbfs = 20.0f * log10f(max_abs / 32768.0f + 1e-9f);
                meter.zero_hops = max_abs == 0 ? meter.zero_hops + 1 : 0;

                dsps_fft2r_fc32(app->_fft_buffer, N_SAMPLES);
                dsps_bit_rev_fc32(app->_fft_buffer, N_SAMPLES);

                // Skip DC and double band width every eight columns for
                // finer bass detail. Only the strongest bin needs a log.
                int bin = 1;
                for (int band = 0; band < STRIPE_COUNT; ++band) {
                    const int end = band == STRIPE_COUNT - 1 ? N_SAMPLES / 2 : bin + (1 << (band / 8));
                    float power = 0.0f;
                    for (; bin < end; ++bin) {
                        const float re = app->_fft_buffer[2 * bin];
                        const float im = app->_fft_buffer[2 * bin + 1];
                        power = fmaxf(power, re * re + im * im);
                    }
                    constexpr float reference = (N_SAMPLES / 2) * (N_SAMPLES / 2);
                    const float db = std::clamp(10.0f * log10f(power / reference + 1e-10f) + 10.0f, -90.0f, 0.0f);
                    float &smooth = app->_smooth_spectrum[ch][band];
                    smooth = first_frame ? db : smooth + (db - smooth) * (db > smooth ? 0.65f : 0.30f);
                }
            }

            first_frame = false;
            portENTER_CRITICAL(&app->_spectrum_mux);
            std::memcpy(
                app->_published_spectrum,
                app->_smooth_spectrum,
                sizeof(app->_published_spectrum)
            );
            std::memcpy(app->_published_meter, meters, sizeof(meters));
            portEXIT_CRITICAL(&app->_spectrum_mux);
            taskYIELD();
        }

        // Only this worker opens, reads and closes the shared codec. Publishing the
        // terminal state after stop lets pause() safely hand it to MusicPlayer.
        if (capture_failed) {
            app->_capture_requested.store(false);
        }
        app->releaseCodec(capture_failed ? CaptureState::Error : CaptureState::Idle);
    }

    if (!app->_codec_released.load()) {
        (void)app->releaseCodec(CaptureState::Idle);
    } else if (app->_codec_release_result.load() == ESP_OK) {
        app->_capture_state.store(CaptureState::Idle);
    }
    app->_audio_task_handle.store(nullptr);
    app->_worker_stopped.store(true);
    vTaskDelete(NULL);
}

void SpecAnalyzer::setStyle(int style)
{
    const int count = static_cast<int>(Style::Max);
    style = (style % count + count) % count;
    _style = static_cast<Style>(style);
    _held = false;
    for (auto &area : _sectors) {
        area = {W, H, -1, -1};
    }
    _last_label_tick = lv_tick_get();
    std::fill_n(_draw_buf, static_cast<size_t>(W) * H, 0);
    std::memset(_drawn, 0, sizeof(_drawn));
    lv_obj_invalidate(_canvas);
    std::memset(_visual_peak, 0, sizeof(_visual_peak));
    if (_style_label) {
        lv_anim_delete(_style_label, nullptr);
        lv_label_set_text(_style_label, STYLE_NAMES[style]);
        lv_obj_set_style_opa(_style_label, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_fade_out(_style_label, 400, 1200);
    }
    for (int i = 0; i < count; ++i) {
        if (_page_dots[i]) {
            const bool active = i == style;
            lv_obj_set_width(_page_dots[i], active ? 22 : 8);
            lv_obj_set_style_bg_opa(_page_dots[i], active ? LV_OPA_COVER : LV_OPA_40, LV_PART_MAIN);
        }
    }
    for (int ch = 0; ch < MIC_COUNT; ++ch) {
        if (_mic_labels[ch]) {
            if (_style == Style::MicTest) {
                lv_obj_remove_flag(_mic_labels[ch], LV_OBJ_FLAG_HIDDEN);
            } else {
                lv_obj_add_flag(_mic_labels[ch], LV_OBJ_FLAG_HIDDEN);
            }
        }
    }
    if (_style == Style::MicTest) {
        updateMicLabels();
    }
}

void SpecAnalyzer::canvas_event_cb(lv_event_t *event)
{
    auto *app = static_cast<SpecAnalyzer *>(lv_event_get_user_data(event));
    lv_indev_t *indev = lv_indev_active();
    if (!app || !indev) {
        return;
    }
    const lv_dir_t direction = lv_indev_get_gesture_dir(indev);
    if (lv_event_get_code(event) == LV_EVENT_SHORT_CLICKED) {
        lv_point_t point;
        lv_indev_get_point(indev, &point);
        if (direction != LV_DIR_NONE || point.y >= H - 20) {
            return;
        }
        app->_held = !app->_held;
        lv_anim_delete(app->_style_label, nullptr);
        lv_obj_set_style_opa(app->_style_label, LV_OPA_COVER, LV_PART_MAIN);
        if (app->_held) {
            lv_label_set_text(app->_style_label, LV_SYMBOL_PAUSE "  Tap to resume");
        } else {
            lv_label_set_text(app->_style_label, STYLE_NAMES[static_cast<int>(app->_style)]);
            lv_obj_fade_out(app->_style_label, 250, 500);
        }
    } else if (direction == LV_DIR_LEFT || direction == LV_DIR_RIGHT) {
        app->setStyle(static_cast<int>(app->_style) + (direction == LV_DIR_LEFT ? 1 : -1));
        lv_indev_wait_release(indev);
    }
}

void SpecAnalyzer::updateLevels(void)
{
    for (int ch = 0; ch < MIC_COUNT; ++ch) {
        for (int band = 0; band < STRIPE_COUNT; ++band) {
            float norm = fmaxf(0.0f, fminf(1.0f, (_render_spectrum[ch][band] + 90.0f) / 90.0f));
            const float target = powf(norm, 0.8f);
            float &level = _level[ch][band];
            level += (target - level) * (target > level ? 0.55f : 0.18f);
            float &peak = _visual_peak[ch][band];
            peak = fmaxf(level, peak - (0.003f + peak * 0.008f));
        }
        _shown_rms_db[ch] += (_render_meter[ch].rms_db - _shown_rms_db[ch]) * 0.3f;
    }
}

void SpecAnalyzer::updateMicLabels(void)
{
    for (int ch = 0; ch < MIC_COUNT; ++ch) {
        if (!_mic_labels[ch]) {
            continue;
        }
        const int other = (ch + 1) % MIC_COUNT;
        const char *verdict = "OK";
        uint32_t color = 0x4CAF50;
        if (_render_meter[ch].zero_hops >= NO_DATA_HOPS) {
            verdict = "NO DATA";
            color = 0xF44336;
        } else if (_render_meter[ch].peak_dbfs >= -1.0f) {
            verdict = "CLIP";
            color = 0xFF9800;
        } else if (_shown_rms_db[ch] < -75.0f) {
            verdict = "QUIET";
            color = 0x9E9E9E;
        } else if (_shown_rms_db[ch] < _shown_rms_db[other] - 20.0f) {
            verdict = "LOW";
            color = 0xFF9800;
        }
        char text[40];
        std::snprintf(text, sizeof(text), "MIC%d   %d dBFS   %s", ch + 1,
                      static_cast<int>(lroundf(_shown_rms_db[ch])), verdict);
        if (std::strcmp(lv_label_get_text(_mic_labels[ch]), text) != 0) {
            lv_label_set_text(_mic_labels[ch], text);
            lv_obj_set_style_text_color(_mic_labels[ch], lv_color_hex(color), LV_PART_MAIN);
        }
    }
}

void SpecAnalyzer::invalidate(int x1, int y1, int x2, int y2)
{
    lv_area_t canvas;
    lv_obj_get_coords(_canvas, &canvas);
    const lv_area_t dirty = {canvas.x1 + x1, canvas.y1 + y1, canvas.x1 + x2, canvas.y1 + y2};
    lv_obj_invalidate_area(_canvas, &dirty);
}

void SpecAnalyzer::drawColumns()
{
    // An area per stripe would overflow LVGL's invalidation queue. Group
    // adjacent columns, keeping the baseline and empty margins off the bus.
    constexpr int group = 8;
    static_assert(STRIPE_COUNT % group == 0);
    constexpr int pitch = (W - 48) / STRIPE_COUNT;
    constexpr int left = (W - pitch * STRIPE_COUNT) / 2;
    constexpr int base_height = 3;
    const uint16_t white = lv_color_to_u16(lv_color_white());
    const bool dual = _style == Style::MicTest;
    const int range = (dual ? MIC_PANEL_HEIGHT : 194) - base_height;
    for (int ch = 0; ch < (dual ? MIC_COUNT : 1); ++ch) {
        const int base = dual ? MIC_PANEL_TOP[ch] + MIC_PANEL_HEIGHT : 300;
        for (int first = 0; first < STRIPE_COUNT; first += group) {
            const int start = left + first * pitch;
            int top = H, bottom = -1;
            int mirror_top = H, mirror_bottom = -1;
            for (int band = first; band < first + group; ++band) {
                const int height = base_height + static_cast<int>(_level[ch][band] * range);
                const int peak = base_height + static_cast<int>(_visual_peak[ch][band] * range);
                auto &prev = _drawn[ch][band];
                if (prev.height == height && prev.peak == peak) {
                    continue;
                }
                const int x = left + band * pitch;
                const int right = x + pitch - 3;
                const int y1 = base - std::max<int>(prev.peak, peak) - 2;
                const int y2 = base - std::min<int>(prev.height, height);
                // Redraw the cap and the moving tip. Everything below the
                // shorter of the old/new bars already has the right color.
                fill_rect(_draw_buf, x, y1, right, base - height - 1, 0);
                fill_rect(_draw_buf, x, base - height, right, y2, _band_color[ch][band]);
                fill_rect(_draw_buf, x, base - peak - 2, right, base - peak - 1, white);
                top = std::min(top, y1);
                bottom = std::max(bottom, y2);

                if (!dual && prev.height / 3 != height / 3) {
                    const int first_y = base + 4 + std::min<int>(prev.height, height) / 3;
                    const int last_y = base + 3 + std::max<int>(prev.height, height) / 3;
                    fill_rect(_draw_buf, x, first_y, right, last_y,
                              height > prev.height ? _band_faint[band] : 0);
                    mirror_top = std::min(mirror_top, first_y);
                    mirror_bottom = std::max(mirror_bottom, last_y);
                }
                prev = {static_cast<uint8_t>(height), static_cast<uint8_t>(peak)};
            }
            if (top <= bottom) {
                invalidate(start, top, start + group * pitch - 1, bottom);
            }
            if (mirror_top <= mirror_bottom) {
                invalidate(start, mirror_top, start + group * pitch - 1, mirror_bottom);
            }
        }
    }
}

// Include the stroke and its anti-aliased edge around this endpoint.
static void include_point(lv_area_t &area, float x, float y)
{
    area.x1 = std::min(area.x1, static_cast<int32_t>(x) - 3);
    area.y1 = std::min(area.y1, static_cast<int32_t>(y) - 3);
    area.x2 = std::max(area.x2, static_cast<int32_t>(x) + 4);
    area.y2 = std::max(area.y2, static_cast<int32_t>(y) + 4);
}

void SpecAnalyzer::drawCircle()
{
    // Track each arc separately to leave the hollow center and corners
    // untouched. Erase all old arcs before painting overlapping neighbors.
    static_assert(STRIPE_COUNT % SECTORS == 0);
    const int count = _style == Style::Radial ? SECTORS + 1 : SECTORS;
    lv_area_t next[SECTORS + 1];
    for (int i = 0; i < count; ++i) {
        next[i] = {W, H, -1, -1};
        const auto &old = _sectors[i];
        if (old.x1 <= old.x2) {
            fill_rect(_draw_buf, old.x1, old.y1, old.x2, old.y2, 0);
        }
    }
    if (_style == Style::Radial) {
        drawRadial(next);
    } else {
        drawHalo(next);
    }
    for (int i = 0; i < count; ++i) {
        const auto &old = _sectors[i];
        invalidate(std::min(old.x1, next[i].x1), std::min(old.y1, next[i].y1),
                   std::max(old.x2, next[i].x2), std::max(old.y2, next[i].y2));
        _sectors[i] = next[i];
    }
}

void SpecAnalyzer::drawRadial(lv_area_t *areas)
{
    const float cx = W / 2.0f;
    const float cy = H / 2.0f;
    float energy = 0.0f;
    for (int band = 0; band < STRIPE_COUNT / 4; ++band) energy += _level[0][band];
    energy /= STRIPE_COUNT / 4;
    const float pulse = 56 + energy * 30;
    aa_disc(_draw_buf, cx, cy, pulse,
            lv_color_to_u16(lv_color_hsv_to_rgb(200, 80, 25 + static_cast<uint8_t>(energy * 55))));
    aa_disc(_draw_buf, cx, cy, pulse - 4,
            lv_color_to_u16(lv_color_hsv_to_rgb(200, 80, 12 + static_cast<uint8_t>(energy * 30))));
    include_point(areas[SECTORS], cx - pulse, cy - pulse);
    include_point(areas[SECTORS], cx + pulse, cy + pulse);

    for (int spoke = 0; spoke < STRIPE_COUNT; ++spoke) {
        const int band = spoke < STRIPE_COUNT / 2 ? 2 * spoke : 2 * (STRIPE_COUNT - 1 - spoke);
        const auto &d = _directions[spoke * 2 + 1];
        const float tip = 102.0f + _level[0][band] * 118.0f;
        const float peak = 106.0f + _visual_peak[0][band] * 118.0f;
        aa_line(_draw_buf, cx + d.x * 96, cy + d.y * 96,
                cx + d.x * tip, cy + d.y * tip, 4.5f, _band_color[0][band]);
        aa_disc(_draw_buf, cx + d.x * peak, cy + d.y * peak, 2.0f, lv_color_to_u16(lv_color_white()));
        auto &area = areas[spoke / (STRIPE_COUNT / SECTORS)];
        include_point(area, cx + d.x * 96, cy + d.y * 96);
        include_point(area, cx + d.x * peak, cy + d.y * peak);
    }
}

void SpecAnalyzer::drawHalo(lv_area_t *areas)
{
    const float cx = W / 2.0f;
    const float cy = H / 2.0f;
    Point prev{}, prev_peak{};
    for (int point = 0; point <= POINTS; ++point) {
        const int index = point % POINTS;
        const int band = index < STRIPE_COUNT ? index : POINTS - 1 - index;
        const auto &d = _directions[index];
        const float radius = 112.0f + _level[0][band] * 96.0f;
        const float peak = 120.0f + _visual_peak[0][band] * 96.0f;
        const Point p{cx + d.x * radius, cy + d.y * radius};
        const Point q{cx + d.x * peak, cy + d.y * peak};
        if (point > 0) {
            const int color = point <= STRIPE_COUNT ? point - 1 : POINTS - point;
            aa_line(_draw_buf, prev_peak.x, prev_peak.y, q.x, q.y, 1.5f, _band_dim[color]);
            aa_line(_draw_buf, prev.x, prev.y, p.x, p.y, 3.5f, _band_color[0][color]);
            auto &area = areas[(point - 1) / (POINTS / SECTORS)];
            include_point(area, prev.x, prev.y);
            include_point(area, prev_peak.x, prev_peak.y);
            include_point(area, p.x, p.y);
            include_point(area, q.x, q.y);
        }
        prev = p;
        prev_peak = q;
    }
}

// The worker publishes FFT bins; all drawing and touch-driven style changes stay in LVGL's task.
void SpecAnalyzer::timer_cb(lv_timer_t *timer)
{
    auto *app = static_cast<SpecAnalyzer *>(lv_timer_get_user_data(timer));
    if (!app || !app->_canvas || !app->_draw_buf || app->_held) {
        return;
    }
    portENTER_CRITICAL(&app->_spectrum_mux);
    std::memcpy(app->_render_spectrum, app->_published_spectrum, sizeof(app->_render_spectrum));
    std::memcpy(app->_render_meter, app->_published_meter, sizeof(app->_render_meter));
    portEXIT_CRITICAL(&app->_spectrum_mux);
    app->updateLevels();
    if (app->_style == Style::MicTest || app->_style == Style::Bars) {
        app->drawColumns();
        if (app->_style == Style::MicTest && lv_tick_elaps(app->_last_label_tick) >= LABEL_UPDATE_MS) {
            app->updateMicLabels();
            app->_last_label_tick = lv_tick_get();
        }
    } else {
        app->drawCircle();
    }
}

} // namespace esp_brookesia::apps
