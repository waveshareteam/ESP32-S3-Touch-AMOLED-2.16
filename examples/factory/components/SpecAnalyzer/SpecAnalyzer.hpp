#pragma once

#include <atomic>

#include "systems/phone/esp_brookesia_phone_app.hpp"
#include "esp_dsp.h"
#include "bsp/esp-bsp.h"
#include "bsp_board_extra.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace esp_brookesia::apps
{
    class SpecAnalyzer : public systems::phone::App
    {
    public:
        static SpecAnalyzer *requestInstance(bool use_status_bar = false, bool use_navigation_bar = false);
        ~SpecAnalyzer();

        using systems::phone::App::endRecordResource;
        using systems::phone::App::startRecordResource;

    protected:
        SpecAnalyzer(bool use_status_bar, bool use_navigation_bar);

        bool run(void) override;
        bool back(void) override;
        bool close(void) override;
        bool init(void) override;
        bool deinit(void) override;
        bool pause(void) override;
        bool resume(void) override;

    private:
        static SpecAnalyzer *_instance;

        enum class CaptureState : uint8_t {
            Idle,
            Starting,
            Running,
            Stopping,
            Error,
        };

        static constexpr uint16_t N_SAMPLES = 1024;
        // ES7210 serializes [MIC1, MIC3(reference), MIC2, MIC4]. Preserve the
        // complete frame, then select the two front microphones for the FFT.
        static constexpr uint16_t TDM_SLOT_COUNT = CODEC_VOICE_INPUT_CHANNELS;
        static constexpr uint16_t CAPTURE_TDM_SLOT_MASK =
            BSP_EXTRA_ES7210_TDM_ALL_SLOTS_MASK;
        static constexpr uint16_t CAPTURE_CHANNELS = TDM_SLOT_COUNT;
        static constexpr uint16_t MIC_COUNT = 2;
        static constexpr uint16_t MIC1_CHANNEL_INDEX = 0;
        static constexpr uint16_t MIC2_CHANNEL_INDEX = 2;
        static constexpr uint16_t MIC_GAIN_MASK =
            BSP_EXTRA_ES7210_PHYSICAL_FRONT_MIC_MASK;
        static constexpr uint16_t STRIPE_COUNT = 48;
        static constexpr uint16_t CANVAS_WIDTH = BSP_LCD_H_RES;
        static constexpr uint16_t CANVAS_HEIGHT = BSP_LCD_V_RES;

        enum class Style : uint8_t {
            MicTest = 0,
            Bars,
            Radial,
            Halo,
            Max,
        };

        lv_obj_t *_canvas;
        lv_obj_t *_style_label;
        lv_obj_t *_mic_labels[MIC_COUNT];
        lv_obj_t *_page_dots[static_cast<int>(Style::Max)];
        Style _style;
        lv_timer_t *_timer;
        std::atomic<TaskHandle_t> _audio_task_handle;
        std::atomic<bool> _capture_requested;
        std::atomic<bool> _worker_exit;
        std::atomic<bool> _worker_stopped;
        std::atomic<bool> _codec_released;
        std::atomic<esp_err_t> _codec_release_result;
        std::atomic<bool> _audio_session_acquired;
        std::atomic<CaptureState> _capture_state;
        portMUX_TYPE _spectrum_mux;

        // Dual-microphone visualization buffers.
        __attribute__((aligned(16))) int16_t _raw_data[N_SAMPLES * CAPTURE_CHANNELS]; // Packed microphone samples
        __attribute__((aligned(16))) float _wind[N_SAMPLES];                      // Shared Hann window
        __attribute__((aligned(16))) float _fft_buffer[N_SAMPLES * 2]; // One channel at a time
        float _smooth_spectrum[MIC_COUNT][STRIPE_COUNT];                          // Audio-task-owned smoothing state
        float _published_spectrum[MIC_COUNT][STRIPE_COUNT];                       // Protected cross-task snapshot
        float _render_spectrum[MIC_COUNT][STRIPE_COUNT];                          // LVGL-task-owned render snapshot
        float _level[MIC_COUNT][STRIPE_COUNT];                                    // UI-owned normalized levels
        float _visual_peak[MIC_COUNT][STRIPE_COUNT];                              // UI-owned normalized peaks
        struct Meter {
            float rms_db = -90.0f;
            float peak_dbfs = -90.0f;
            uint32_t zero_hops = 0;
        };
        Meter _published_meter[MIC_COUNT];
        Meter _render_meter[MIC_COUNT];
        float _shown_rms_db[MIC_COUNT];

        struct Column {
            uint8_t height;
            uint8_t peak;
        };
        Column _drawn[MIC_COUNT][STRIPE_COUNT] = {};
        static constexpr int SECTORS = 12;
        static constexpr int POINTS = STRIPE_COUNT * 2;
        struct Point {
            float x;
            float y;
        };
        Point _directions[POINTS];
        lv_area_t _sectors[SECTORS + 1]; // Last entry covers the radial center.
        uint32_t _last_label_tick = 0;
        bool _held = false;

        uint16_t _band_color[MIC_COUNT][STRIPE_COUNT];
        uint16_t _band_dim[STRIPE_COUNT];
        uint16_t _band_faint[STRIPE_COUNT];
        uint16_t *_draw_buf; // PSRAM-preferred RGB565 canvas draw buffer

        bool ensureAudioTask(void);
        bool stopAudioTask(TickType_t timeout_ticks);
        bool releaseCodec(CaptureState success_state);
        void destroyUi(void);
        void setStyle(int style);
        void updateLevels(void);
        void updateMicLabels(void);
        void drawColumns(void);
        void drawCircle(void);
        void invalidate(int x1, int y1, int x2, int y2);
        void drawRadial(lv_area_t *areas);
        void drawHalo(lv_area_t *areas);
        static void audio_fft_task(void *pvParameters);
        static void timer_cb(lv_timer_t *timer);
        static void canvas_event_cb(lv_event_t *event);
    };
}
