#include "config.h"

#if DEEP_DOG_POV_ENABLE

#include "pov/pov_engine.h"

#include <cJSON.h>
#include <esp_log.h>
#include <esp_rom_sys.h>
#include <esp_timer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>

#include "audio_service.h"
#include "net/deep_dog_sntp.h"
#include "pov/pov_bitmap.h"
#include "pov/pov_colors.h"
#include "pov/pov_font.h"
#if DEEP_DOG_IMU_ENABLE
#include "sensor/imu_switch.h"
#endif

#define TAG "pov"

namespace {

constexpr int kStride = DEEP_DOG_POV_FRAME_STRIDE;

inline uint8_t ScaleByte(uint8_t v, int scale) {
    return static_cast<uint8_t>((static_cast<int>(v) * scale) / 255);
}

void AddGameToJson(cJSON* root, const PovGame& g) {
    cJSON* o = cJSON_CreateObject();
    if (!o) {
        return;
    }
    cJSON_AddBoolToObject(o, "active", g.Active());
    cJSON_AddBoolToObject(o, "won", g.Won());
    cJSON_AddBoolToObject(o, "lost", g.Lost());
    cJSON_AddNumberToObject(o, "cleared", g.Cleared());
    cJSON_AddNumberToObject(o, "total", g.Total());
    cJSON_AddNumberToObject(o, "spawned", g.Spawned());
    cJSON_AddNumberToObject(o, "speed", g.Speed());
    cJSON_AddNumberToObject(o, "step_ms", g.StepMsValue());
    cJSON_AddNumberToObject(o, "nearest_row", g.NearestPos());
    const int nc = g.NearestColor();
    cJSON_AddStringToObject(o, "nearest",
                            (nc >= 0 && nc < kPovColorCount) ? kPovColors[nc].zh : "");
    cJSON* colors = cJSON_CreateArray();
    if (colors) {
        for (int i = 0; i < DEEP_DOG_POV_GAME_COLOR_COUNT && i < kPovColorCount; ++i) {
            cJSON_AddItemToArray(colors, cJSON_CreateString(kPovColors[i].zh));
        }
        cJSON_AddItemToObject(o, "colors", colors);
    }
    cJSON_AddStringToObject(o, "last_result", g.LastResult());
    cJSON* shot = cJSON_CreateObject();
    if (shot) {
        cJSON_AddBoolToObject(shot, "active", g.ShotActive());
        cJSON_AddNumberToObject(shot, "pos", g.ShotPos());
        const int sc = g.ShotColor();
        cJSON_AddStringToObject(shot, "color",
                                (sc >= 0 && sc < kPovColorCount) ? kPovColors[sc].zh : "");
        cJSON_AddItemToObject(o, "shot", shot);
    }
    cJSON_AddItemToObject(root, "game", o);
}

void AddWordToJson(cJSON* root, const PovWordGame& w, bool with_meaning) {
    cJSON_AddBoolToObject(root, "active", w.Active());
    cJSON_AddNumberToObject(root, "round", w.Round());
    cJSON_AddNumberToObject(root, "score", w.Score());
    cJSON_AddNumberToObject(root, "streak", w.Streak());
    cJSON_AddBoolToObject(root, "revealed", w.Revealed());
    cJSON_AddStringToObject(root, "word", w.Active() ? w.Word() : "");
    if (with_meaning) {
        cJSON_AddStringToObject(root, "meaning", w.Active() ? w.Meaning() : "");
    }
}

/**
 * 逐列时长表：总时长不变，只在列间重新分配。
 * profile=1 用 u(k)=acos(1-2k/N)/π 的角度均匀划分，中间列短、两端列长；
 * 权重夹紧到 [0.35/N, 2.5/N] 再归一化，避免端列被拉到不可控。
 */
void ComputeScanProfile(int cols, int64_t base_us, int profile, int64_t* out, int* out_count) {
    if (!out || !out_count) {
        return;
    }
    *out_count = 0;
    if (cols <= 0 || cols > DEEP_DOG_POV_MAX_COLS || base_us <= 0) {
        return;
    }
    if (profile != 1) {
        for (int k = 0; k < cols; ++k) {
            out[k] = base_us;
        }
        *out_count = cols;
        return;
    }
    /* 只做轻微差异：权重夹在平均列间隔的 80%..125%，避免端列被拉得过宽、中间被压得过短 */
    const double wmin = static_cast<double>(DEEP_DOG_POV_TRIGGER_WEIGHT_MIN_PCT) / 100.0 / cols;
    const double wmax = static_cast<double>(DEEP_DOG_POV_TRIGGER_WEIGHT_MAX_PCT) / 100.0 / cols;
    double w[DEEP_DOG_POV_MAX_COLS] = {};
    double sum = 0.0;
    for (int k = 0; k < cols; ++k) {
        const double u0 = acos(1.0 - 2.0 * k / cols) / M_PI;
        const double u1 = acos(1.0 - 2.0 * (k + 1) / cols) / M_PI;
        double wk = u1 - u0;
        if (wk < wmin) {
            wk = wmin;
        }
        if (wk > wmax) {
            wk = wmax;
        }
        w[k] = wk;
        sum += wk;
    }
    const int64_t total_us = base_us * cols;
    for (int k = 0; k < cols; ++k) {
        int64_t iv = static_cast<int64_t>(total_us * (w[k] / sum));
        if (iv < DEEP_DOG_POV_TRIGGER_MIN_INTERVAL_US) {
            iv = DEEP_DOG_POV_TRIGGER_MIN_INTERVAL_US;
        }
        if (iv > DEEP_DOG_POV_TRIGGER_MAX_INTERVAL_US) {
            iv = DEEP_DOG_POV_TRIGGER_MAX_INTERVAL_US;
        }
        out[k] = iv;
    }
    *out_count = cols;
}

/** 动感秀效果名（POV-09，与 set_show 的 effect 序号一致） */
const char* ShowEffectName(int effect) {
    static const char* kNames[DEEP_DOG_POV_SHOW_EFFECT_COUNT] = {
        "wave", "pulse", "collide", "vortex", "rain", "aura",
        "chase", "comet", "ripple", "firefly", "theater", "lightning",
    };
    if (effect < 0 || effect >= DEEP_DOG_POV_SHOW_EFFECT_COUNT) {
        return "";
    }
    return kNames[effect];
}

std::string DumpJson(cJSON* root) {
    if (!root) {
        return "{}";
    }
    char* printed = cJSON_PrintUnformatted(root);
    std::string out = printed ? printed : "{}";
    if (printed) {
        cJSON_free(printed);
    }
    cJSON_Delete(root);
    return out;
}

void FillClock(char* buf, size_t n) {
    if (!DeepDogClockIsSynced()) {
        snprintf(buf, n, "--:--");
        return;
    }
    const time_t t = static_cast<time_t>(DeepDogNowUnixSec() + DEEP_DOG_POV_CLOCK_UTC_OFFSET_SEC);
    struct tm tmv {};
    gmtime_r(&t, &tmv);
    /* 只要分:秒（5 字=40 列），比 HH:MM:SS 窄，视觉暂留更清晰 */
    strftime(buf, n, "%M:%S", &tmv);
}

/**
 * 静态模式彩虹：色相随时间缓慢旋转 + 沿灯带固定色差 + 亮度缓慢起伏。
 * 让静止不挥动时也是柔和多彩渐变，而不是每 256ms 快速换色。
 */
PovRgb SlowRainbow(int row, int rows, uint32_t now_ms) {
    const float t = static_cast<float>(now_ms % DEEP_DOG_POV_RAINBOW_PERIOD_MS) /
                    static_cast<float>(DEEP_DOG_POV_RAINBOW_PERIOD_MS);
    float hue = t * 360.0f;
    if (rows > 0) {
        hue += static_cast<float>(DEEP_DOG_POV_RAINBOW_SPREAD_DEG) *
               (static_cast<float>(row) / static_cast<float>(rows));
    }
    const float pp = static_cast<float>(now_ms % DEEP_DOG_POV_RAINBOW_PULSE_PERIOD_MS) /
                     static_cast<float>(DEEP_DOG_POV_RAINBOW_PULSE_PERIOD_MS);
    const float depth = static_cast<float>(DEEP_DOG_POV_RAINBOW_PULSE_DEPTH) / 100.0f;
    const float v = 1.0f - depth * (0.5f - 0.5f * cosf(pp * 6.2831853f));
    return PovHsvToRgb(hue, 1.0f, v);
}

/**
 * 与给定颜色色相相差 180° 的高饱和色，用于时钟冒号与数字区分。
 * 灰度/白色输入退化为青色，保证总有对比。
 */
PovRgb ContrastColor(PovRgb c) {
    const float r = static_cast<float>(c.r) / 255.0f;
    const float g = static_cast<float>(c.g) / 255.0f;
    const float b = static_cast<float>(c.b) / 255.0f;
    const float mx = std::max(r, std::max(g, b));
    const float mn = std::min(r, std::min(g, b));
    const float d = mx - mn;
    float h = 0.0f;
    if (d > 0.0001f) {
        if (mx == r) {
            h = 60.0f * fmodf((g - b) / d, 6.0f);
        } else if (mx == g) {
            h = 60.0f * ((b - r) / d + 2.0f);
        } else {
            h = 60.0f * ((r - g) / d + 4.0f);
        }
    }
    return PovHsvToRgb(h + 180.0f, 1.0f, 1.0f);
}

#if DEEP_DOG_POV_DEBUG_DUMP
void DumpFrame(const uint8_t* frame, int rows, int cols) {
    char line[DEEP_DOG_POV_MAX_COLS + 1];
    for (int y = 0; y < rows; ++y) {
        int n = 0;
        for (int x = 0; x < cols; ++x) {
            line[n++] = frame[y * kStride + x] ? '#' : '.';
        }
        line[n] = '\0';
        ESP_LOGI(TAG, "pov %s", line);
    }
}
#endif

}  // namespace

PovEngine::PovEngine() {
    out_vec_.assign(rows_, StripColor{0, 0, 0});
    out2_vec_.assign(rows_, StripColor{0, 0, 0});
    game_.SetField(rows_);
    pal_.n = 0;
    pal_.c[0] = {0, 0, 0};
    pal_.n = 1;
}

PovEngine::~PovEngine() {
    Stop();
    delete strip_;
    strip_ = nullptr;
    delete strip2_;
    strip2_ = nullptr;
}

uint32_t PovEngine::NowMs() {
    return static_cast<uint32_t>(esp_timer_get_time() / 1000);
}

bool PovEngine::Init(int gpio, int led_count) {
    if (gpio == GPIO_NUM_NC || led_count < DEEP_DOG_POV_MIN_COLUMNS ||
        led_count > DEEP_DOG_POV_MAX_ROWS) {
        ESP_LOGE(TAG, "pov init bad gpio=%d count=%d", gpio, led_count);
        return false;
    }
    rows_ = led_count;
    cols_ = std::max(DEEP_DOG_POV_MIN_COLUMNS, std::min(cols_, DEEP_DOG_POV_MAX_COLS));
    interval_ms_ = std::max(DEEP_DOG_POV_MIN_COLUMN_INTERVAL_MS,
                            std::min(interval_ms_, DEEP_DOG_POV_MAX_COLUMN_INTERVAL_MS));

    strip_ = new CircularStrip(static_cast<gpio_num_t>(gpio), static_cast<uint16_t>(led_count));
    out_vec_.assign(rows_, StripColor{0, 0, 0});
    out2_vec_.assign(rows_, StripColor{0, 0, 0});
    game_.SetField(rows_);

#if DEEP_DOG_POV_STRIP1_ENABLE
    if (DEEP_DOG_POV_STRIP1_GPIO != GPIO_NUM_NC && DEEP_DOG_POV_STRIP1_COUNT == rows_) {
        strip2_ = new CircularStrip(static_cast<gpio_num_t>(DEEP_DOG_POV_STRIP1_GPIO),
                                    static_cast<uint16_t>(DEEP_DOG_POV_STRIP1_COUNT));
        interval_ms_ = std::max(interval_ms_, DEEP_DOG_POV_DUAL_MIN_INTERVAL_MS);
    } else if (DEEP_DOG_POV_STRIP1_GPIO != GPIO_NUM_NC) {
        ESP_LOGW(TAG, "pov strip1 skipped: count=%d != rows=%d",
                 static_cast<int>(DEEP_DOG_POV_STRIP1_COUNT), rows_);
    }
#endif

    std::vector<StripColor> zeros(rows_, StripColor{0, 0, 0});
    const int64_t t0 = esp_timer_get_time();
    strip_->SetMultiColors(zeros);
    if (strip2_) {
        strip2_->SetMultiColors(zeros);
    }
    const int64_t refresh_us = esp_timer_get_time() - t0;

    ESP_LOGI(TAG, "pov init gpio=%d rows=%d cols=%d interval=%dms refresh=%dus surfaces=%d",
             gpio, rows_, cols_, interval_ms_, static_cast<int>(refresh_us), strip2_ ? 2 : 1);
    RebuildFrameLocked();
    return true;
}

void PovEngine::Start() {
    if (!strip_ || running_) {
        return;
    }
    running_ = true;
    const BaseType_t ok = xTaskCreatePinnedToCore(TaskEntry, "pov_scan", DEEP_DOG_POV_TASK_STACK,
                                                  this, DEEP_DOG_POV_TASK_PRIO, &task_,
                                                  DEEP_DOG_POV_TASK_CORE);
    if (ok != pdPASS) {
        running_ = false;
        task_ = nullptr;
        ESP_LOGE(TAG, "pov task create failed");
        return;
    }
    ESP_LOGI(TAG, "pov task started core=%d prio=%d", DEEP_DOG_POV_TASK_CORE,
             DEEP_DOG_POV_TASK_PRIO);
}

void PovEngine::Stop() {
    if (!running_) {
        return;
    }
    running_ = false;
    if (AudioService* audio = audio_service_.load()) {
        audio->EnableInputMonitor(false);
        audio->EnableSampleTap(false);
    }
    if (task_) {
        vTaskDelay(pdMS_TO_TICKS(30));
        vTaskDelete(task_);
        task_ = nullptr;
    }
    if (strip_) {
        strip_->SetAllColor({0, 0, 0});
    }
    if (strip2_) {
        strip2_->SetAllColor({0, 0, 0});
    }
}

void PovEngine::TaskEntry(void* arg) {
    static_cast<PovEngine*>(arg)->TaskLoop();
    vTaskDelete(nullptr);
}

void PovEngine::UpdateRefreshStats(int64_t us) {
    if (refresh_count_ == 0 || us < refresh_min_us_) {
        refresh_min_us_ = us;
    }
    if (us > refresh_max_us_) {
        refresh_max_us_ = us;
    }
    refresh_sum_us_ += us;
    ++refresh_count_;
    if ((refresh_count_ % 2048) == 0) {
        ESP_LOGI(TAG, "pov refresh us min=%d avg=%d max=%d",
                 static_cast<int>(refresh_min_us_),
                 static_cast<int>(refresh_sum_us_ / refresh_count_),
                 static_cast<int>(refresh_max_us_));
    }
}

void PovEngine::TaskLoop() {
    int col = 0;
    int64_t next_us = esp_timer_get_time();
    bool off_cleared = false;

    while (running_) {
        PovMode mode;
        int cols;
        int interval_ms;
        bool trigger_en;
        {
            std::lock_guard<std::mutex> lk(mutex_);
            mode = mode_;
            cols = cols_;
            interval_ms = interval_ms_;
            trigger_en = trigger_enable_;
        }
        const bool trigger_capable =
            trigger_en && NeedsTrigger(mode) && imu_switch_.load() != nullptr;
        const int pace_ms = interval_ms;
        if (col >= cols) {
            col = 0;
        }

        if (mode == PovMode::kOff) {
            if (!off_cleared) {
                strip_->SetAllColor({0, 0, 0});
                off_cleared = true;
            }
            vTaskDelay(pdMS_TO_TICKS(50));
            next_us = esp_timer_get_time();
            col = 0;
            continue;
        }
        off_cleared = false;

        const int64_t now = esp_timer_get_time();
        if (now < next_us) {
            const int64_t wait = next_us - now;
            if (wait > 12000) {
                vTaskDelay(pdMS_TO_TICKS(static_cast<uint32_t>((wait - 5000) / 1000)));
            } else if (wait > 0) {
                esp_rom_delay_us(static_cast<uint32_t>(wait));
            }
            continue;
        }

        std::string announce;
        bool need_send = false;
        bool used_trigger = false;   /* 本轮回合是否走触发路径 */
        bool scan_active = false;    /* 触发路径结束后是否仍在出列 */
        int64_t next_col_us = 0;
        {
            std::lock_guard<std::mutex> lk(mutex_);
            const int64_t live_us = esp_timer_get_time();
            const uint32_t live_ms = static_cast<uint32_t>(live_us / 1000);
            if (mode_ == PovMode::kGame) {
                game_.Update(live_ms);
                if (game_.Won() && !win_announced_) {
                    win_announced_ = true;
                    StartWinLocked(live_ms);
                    announce = "pov_game:win";
                    ESP_LOGI(TAG, "pov game won -> announce");
                }
                if (game_.Lost() && !lose_done_ && !win_anim_) {
                    lose_done_ = true;
                    lose_anim_ = true;
                    win_start_ms_ = live_ms;
                    ESP_LOGI(TAG, "pov game lost nearest=%d", game_.NearestPos());
                }
            }
            now_ms_ = live_ms;
            UpdateSoundLocked(live_ms);

            auto render_legacy = [&]() {
                if (col == 0) {
                    UpdateContentLocked(live_ms, &announce);
                    SampleSwingLocked();
                    swing_reverse_ = pending_swing_reverse_;
                } else if ((col % DEEP_DOG_POV_SWING_SAMPLE_EVERY_COLS) == 0) {
                    SampleSwingLocked();
                }
                const bool reverse = flip_cols_ ^ swing_reverse_;
                const int src_col = reverse ? (cols_ - 1 - col) : col;
                RenderColumnLocked(src_col, out_vec_.data());
                if (strip2_) {
                    const bool mirror2 = (DEEP_DOG_POV_STRIP1_MIRROR_COLS != 0);
                    RenderColumnLocked((mirror2 && cols_ > 0) ? (cols_ - 1 - src_col) : src_col,
                                       out2_vec_.data());
                }
                need_send = true;
            };

            bool trigger_path =
                trigger_enable_ && NeedsTrigger(mode_) && imu_switch_.load() != nullptr;
            if (trigger_path) {
                UpdateContentLocked(live_ms, &announce);
                bool start_new = false;
                const bool imu_ok = PollTriggerLocked(live_us, &start_new);
                if (!imu_ok && trigger_noimu_us_ > 0 &&
                    live_us - trigger_noimu_us_ >= 2000000) {
                    trigger_path = false;  /* IMU 长时间无数据：回退自由扫描 */
                }
                if (trigger_path) {
                    used_trigger = true;
                    if (start_new) {
                        scanning_ = true;
                        scan_col_ = 0;
                        scan_next_us_ = live_us;
                        strip_blanked_ = false;
                        BuildScanProfileLocked();
                    }
                    if (scan_col_ >= cols_) {
                        scanning_ = false;  /* 列数被调小：丢弃当前帧 */
                    }
                    if (scanning_ && live_us >= scan_next_us_) {
                        const bool reverse = (trigger_dir_ < 0) ^ flip_cols_;
                        const int src_col = reverse ? (cols_ - 1 - scan_col_) : scan_col_;
                        RenderColumnLocked(src_col, out_vec_.data());
                        if (strip2_) {
                            const bool mirror2 = (DEEP_DOG_POV_STRIP1_MIRROR_COLS != 0);
                            RenderColumnLocked(
                                (mirror2 && cols_ > 0) ? (cols_ - 1 - src_col) : src_col,
                                out2_vec_.data());
                        }
                        const int64_t fallback_iv =
                            (trigger_interval_us_ > 0)
                                ? trigger_interval_us_
                                : static_cast<int64_t>(interval_ms_) * 1000;
                        const int64_t iv =
                            (scan_iv_count_ == cols_ && scan_col_ < scan_iv_count_)
                                ? scan_iv_us_[scan_col_]
                                : fallback_iv;
                        ++scan_col_;
                        scan_next_us_ += iv;
                        if (scan_col_ >= cols_) {
                            scanning_ = false;
                        }
                        need_send = true;
                    } else if (!scanning_ && !strip_blanked_) {
                        std::fill(out_vec_.begin(), out_vec_.end(), StripColor{0, 0, 0});
                        if (strip2_) {
                            std::fill(out2_vec_.begin(), out2_vec_.end(), StripColor{0, 0, 0});
                        }
                        strip_blanked_ = true;
                        need_send = true;
                    }
                    scan_active = scanning_;
                    next_col_us = scan_next_us_;
                }
            }
            if (!trigger_path) {
                render_legacy();
            }
        }
        if (!announce.empty() && announce_) {
            announce_(announce);
        }

        if (need_send) {
            const int64_t t0 = esp_timer_get_time();
            strip_->SetMultiColors(out_vec_);
            if (strip2_) {
                strip2_->SetMultiColors(out2_vec_);
            }
            UpdateRefreshStats(esp_timer_get_time() - t0);
        }

        ++col;
        if (col >= cols) {
            col = 0;
        }

        if (trigger_capable) {
            /* 触发模式：扫描中精确等到下一列；静止/回退时阻塞让出 CPU，
             * 避免 pov_scan(prio 2) 忙等饿死 IDLE1 触发 Task WDT。 */
            if (used_trigger && scan_active) {
                const int64_t wait = next_col_us - esp_timer_get_time();
                if (wait > 12000) {
                    vTaskDelay(pdMS_TO_TICKS(static_cast<uint32_t>((wait - 4000) / 1000)));
                } else if (wait > 0) {
                    esp_rom_delay_us(static_cast<uint32_t>(wait));
                }
            } else {
                vTaskDelay(1);
            }
            next_us = esp_timer_get_time();
            behind_streak_ = 0;
            continue;
        }

        next_us += static_cast<int64_t>(pace_ms) * 1000;
        const int64_t after = esp_timer_get_time();
        if (next_us < after) {
            next_us = after;
            if (!behind_logged_ && ++behind_streak_ >= 32) {
                behind_logged_ = true;
                ESP_LOGW(TAG, "pov scan behind: interval=%dms refresh too slow", interval_ms);
            }
        } else if (behind_streak_ > 0) {
            behind_streak_ = 0;
        }
    }
}

const char* PovEngine::ModeNameOf(PovMode mode) {
    switch (mode) {
        case PovMode::kOff:
            return "off";
        case PovMode::kDot:
            return "dot";
        case PovMode::kSurface:
            return "surface";
        case PovMode::kText:
            return "text";
        case PovMode::kClock:
            return "clock";
        case PovMode::kWords:
            return "words";
        case PovMode::kSpeak:
            return "speak";
        case PovMode::kFace:
            return "face";
        case PovMode::kImage:
            return "image";
        case PovMode::kSound:
            return "sound";
        case PovMode::kFlow:
            return "flow";
        case PovMode::kSparkle:
            return "sparkle";
        case PovMode::kBreathe:
            return "breathe";
        case PovMode::kMarquee:
            return "marquee";
        case PovMode::kSolid:
            return "solid";
        case PovMode::kGame:
            return "game";
        case PovMode::kShow:
            return "show";
    }
    return "off";
}

const char* PovEngine::ModeName() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return ModeNameOf(mode_);
}

bool PovEngine::ParseMode(const std::string& name, PovMode* out) {
    if (!out) {
        return false;
    }
    if (name == "off") {
        *out = PovMode::kOff;
    } else if (name == "dot" || name == "line") {
        *out = PovMode::kDot;
    } else if (name == "surface" || name == "band") {
        *out = PovMode::kSurface;
    } else if (name == "text" || name == "letter") {
        *out = PovMode::kText;
    } else if (name == "clock") {
        *out = PovMode::kClock;
    } else if (name == "words" || name == "word") {
        *out = PovMode::kWords;
    } else if (name == "speak" || name == "read" || name == "reading") {
        *out = PovMode::kSpeak;
    } else if (name == "face" || name == "emoji") {
        *out = PovMode::kFace;
    } else if (name == "image" || name == "icon" || name == "picture") {
        *out = PovMode::kImage;
    } else if (name == "sound" || name == "vu" || name == "mic") {
        *out = PovMode::kSound;
    } else if (name == "flow" || name == "comet") {
        *out = PovMode::kFlow;
    } else if (name == "sparkle" || name == "twinkle") {
        *out = PovMode::kSparkle;
    } else if (name == "breathe" || name == "breath") {
        *out = PovMode::kBreathe;
    } else if (name == "marquee" || name == "scroll") {
        *out = PovMode::kMarquee;
    } else if (name == "solid" || name == "static" || name == "all") {
        *out = PovMode::kSolid;
    } else if (name == "game" || name == "match") {
        *out = PovMode::kGame;
    } else if (name == "show" || name == "dynamic" || name == "ambient") {
        *out = PovMode::kShow;
    } else {
        return false;
    }
    return true;
}

bool PovEngine::NeedsTrigger(PovMode mode) {
    switch (mode) {
        case PovMode::kText:
        case PovMode::kWords:
        case PovMode::kSpeak:
        case PovMode::kClock:
        case PovMode::kFace:
        case PovMode::kImage:
            return true;
        default:
            /* dot/surface 连续扫描即可；其余模式不需要触发 */
            return false;
    }
}

void PovEngine::SetModeLocked(PovMode mode) {
    const PovMode prev = mode_;
    mode_ = mode;
    win_anim_ = false;
    lose_anim_ = false;
    lose_done_ = false;
    /* 切换模式后重新等一次挥动触发 */
    scanning_ = false;
    trigger_armed_ = false;
    trigger_dir_ = 0;
    strip_blanked_ = false;
    trigger_interval_us_ = 0;
    judge_until_ms_ = 0;
    last_content_ms_ = NowMs();
    /* 识音（POV-09）：离开即关监听/采样；进入清零并开空闲监听（音高模式额外开采样环） */
    if (AudioService* audio = audio_service_.load()) {
        if (prev == PovMode::kSound && mode != PovMode::kSound) {
            audio->EnableSampleTap(false);
            audio->EnableInputMonitor(false);
        } else if (mode == PovMode::kSound) {
            audio->EnableInputMonitor(true);
            audio->EnableSampleTap(sound_source_ == 1);
        }
    }
    if (mode == PovMode::kSound) {
        sound_lit_ = 0.0f;
        sound_level_ = 0;
        sound_pitch_hz_ = 0;
        pitch_conf_hits_ = 0;
        pitch_last_hz_ = 0;
        pitch_last_us_ = 0;
        sound_last_us_ = 0;
    }
    if (mode == PovMode::kShow) {
        show_start_ms_ = NowMs();
    }
    switch (mode) {
        case PovMode::kText:
            text_cycle_ = true;
            seq_index_ = 0;
            RebuildFrameLocked();
            break;
        case PovMode::kClock:
            last_clock_sec_ = -1;
            RebuildFrameLocked();
            break;
        case PovMode::kWords:
            if (!word_game_.Active()) {
                word_game_.Start(NowMs());
            }
            word_flash_until_ms_ = 0;
            word_flash_kind_ = 0;
            SyncWordDisplayLocked();
            break;
        case PovMode::kSpeak:
            if (speak_pages_.empty()) {
                speak_pages_.push_back("READY");
            }
            speak_page_index_ = 0;
            speak_page_start_ms_ = NowMs();
            RebuildFrameLocked();
            break;
        case PovMode::kFace:
            face_index_ = 0;
            RebuildFrameLocked();
            break;
        case PovMode::kImage:
            image_kind_ = ImageKind::kIcon;
            icon_name_ = "smiley";
            RebuildFrameLocked();
            break;
        case PovMode::kGame:
            win_announced_ = false;
            game_.SetField(rows_);
            game_.Start(DEEP_DOG_POV_GAME_DEFAULT_TOTAL, DEEP_DOG_POV_GAME_DEFAULT_SPEED, NowMs());
            break;
        default:
            break;
    }
#if DEEP_DOG_POV_DEBUG_DUMP
    DumpFrame(frame_, rows_, cols_);
#endif
}

bool PovEngine::SetMode(const std::string& name) {
    PovMode mode;
    if (!ParseMode(name, &mode)) {
        return false;
    }
    std::lock_guard<std::mutex> lk(mutex_);
    SetModeLocked(mode);
    ESP_LOGI(TAG, "pov mode=%s", ModeNameOf(mode));
    return true;
}

void PovEngine::NextMode() {
    std::lock_guard<std::mutex> lk(mutex_);
    int next = static_cast<int>(mode_) + 1;
    if (next > static_cast<int>(PovMode::kShow)) {
        next = 0;
    }
    SetModeLocked(static_cast<PovMode>(next));
    ESP_LOGI(TAG, "pov next mode=%s", ModeNameOf(mode_));
}

void PovEngine::PrevMode() {
    std::lock_guard<std::mutex> lk(mutex_);
    int prev = static_cast<int>(mode_) - 1;
    if (prev < 0) {
        prev = static_cast<int>(PovMode::kShow);
    }
    SetModeLocked(static_cast<PovMode>(prev));
    ESP_LOGI(TAG, "pov prev mode=%s", ModeNameOf(mode_));
}

bool PovEngine::SetColor(int r, int g, int b) {
    std::lock_guard<std::mutex> lk(mutex_);
    color_.r = static_cast<uint8_t>(std::max(0, std::min(255, r)));
    color_.g = static_cast<uint8_t>(std::max(0, std::min(255, g)));
    color_.b = static_cast<uint8_t>(std::max(0, std::min(255, b)));
    color_mode_ = PovColorMode::kSolid;
    color_index_ = -1;
    return true;
}

bool PovEngine::SetColorByName(const std::string& name) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (PovIsRainbowName(name.c_str())) {
        color_mode_ = PovColorMode::kRainbow;
        color_index_ = -1;
        return true;
    }
    const int idx = PovColorIndexFromName(name.c_str());
    if (idx < 0) {
        return false;
    }
    color_ = kPovColors[idx].rgb;
    color_mode_ = PovColorMode::kSolid;
    color_index_ = idx;
    return true;
}

void PovEngine::NextColor() {
    std::lock_guard<std::mutex> lk(mutex_);
    int next = color_index_ + 1;
    if (next < 0 || next > kPovColorCount) {
        next = 0;
    }
    if (next == kPovColorCount) {
        color_mode_ = PovColorMode::kRainbow;
        color_index_ = -1;
    } else {
        color_ = kPovColors[next].rgb;
        color_mode_ = PovColorMode::kSolid;
        color_index_ = next;
    }
}

bool PovEngine::SetBrightnessLevel(int level) {
    level = std::max(0, std::min(DEEP_DOG_POV_MAX_BRIGHTNESS_LEVEL, level));
    std::lock_guard<std::mutex> lk(mutex_);
    level_ = level;
    return true;
}

bool PovEngine::SetBrightnessCap(int cap) {
    std::lock_guard<std::mutex> lk(mutex_);
    brightness_cap_ = std::max(8, std::min(255, cap));
    ESP_LOGI(TAG, "pov brightness cap=%d level=%d", brightness_cap_, level_);
    return true;
}

void PovEngine::NextBrightness() {
    std::lock_guard<std::mutex> lk(mutex_);
    level_ = (level_ >= 6) ? 2 : (level_ + 1);
}

bool PovEngine::SetTiming(int columns, int interval_ms) {
    bool changed = false;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        if (columns > 0) {
            const int c = std::max(DEEP_DOG_POV_MIN_COLUMNS,
                                   std::min(DEEP_DOG_POV_MAX_COLS, std::min(columns, rows_)));
            changed = changed || (c != cols_);
            cols_ = c;
        }
        if (interval_ms > 0) {
            const int min_iv = strip2_ ? std::max(DEEP_DOG_POV_MIN_COLUMN_INTERVAL_MS,
                                                  DEEP_DOG_POV_DUAL_MIN_INTERVAL_MS)
                                       : DEEP_DOG_POV_MIN_COLUMN_INTERVAL_MS;
            const int i = std::max(min_iv,
                                   std::min(DEEP_DOG_POV_MAX_COLUMN_INTERVAL_MS, interval_ms));
            changed = changed || (i != interval_ms_);
            interval_ms_ = i;
        }
        game_.SetField(rows_);
        if (changed) {
            RebuildFrameLocked();
        }
    }
    return changed || columns > 0 || interval_ms > 0;
}

void PovEngine::CycleInterval() {
    static const int kPresets[] = {2, 3, 4, 6, 8, 12};
    std::lock_guard<std::mutex> lk(mutex_);
    int next = kPresets[0];
    for (int p : kPresets) {
        if (p > interval_ms_) {
            next = p;
            break;
        }
    }
    if (strip2_) {
        next = std::max(next, DEEP_DOG_POV_DUAL_MIN_INTERVAL_MS);
    }
    interval_ms_ = next;
    ESP_LOGI(TAG, "pov interval=%dms", interval_ms_);
}

bool PovEngine::Configure(int row_offset, int flip_rows, int flip_cols, int band_len) {
    std::lock_guard<std::mutex> lk(mutex_);
    bool rebuild = false;
    if (row_offset >= 0) {
        const int v = std::min(static_cast<int>(DEEP_DOG_POV_MAX_ROWS - 16), row_offset);
        if (v != row_offset_) {
            row_offset_ = v;
            rebuild = true;
        }
    }
    if (flip_rows >= 0) {
        flip_rows_ = flip_rows != 0;
    }
    if (flip_cols >= 0) {
        flip_cols_ = flip_cols != 0;
    }
    if (band_len > 0) {
        band_len_ = std::max(1, std::min(rows_, band_len));
    }
    if (rebuild) {
        RebuildFrameLocked();
    }
    return true;
}

void PovEngine::ToggleFlipRows() {
    std::lock_guard<std::mutex> lk(mutex_);
    flip_rows_ = !flip_rows_;
    ESP_LOGI(TAG, "pov flip_rows=%d", flip_rows_ ? 1 : 0);
}

void PovEngine::SetImuSwitch(DeepDogImuSwitch* sw) {
    imu_switch_.store(sw);
    {
        std::lock_guard<std::mutex> lk(mutex_);
        scanning_ = false;
        trigger_armed_ = false;
        trigger_dir_ = 0;
        strip_blanked_ = false;
        trigger_interval_us_ = 0;
        half_period_us_ = 0;
        last_reversal_us_ = 0;
    }
    ESP_LOGI(TAG, "pov imu %s", sw ? "attached" : "detached");
}

bool PovEngine::SetSwing(int axis, int invert, int enable) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (axis >= 0) {
        if (axis > 3) {
            return false;
        }
        swing_axis_ = axis;
    }
    if (invert >= 0) {
        swing_invert_ = invert != 0;
    }
    if (enable >= 0) {
        swing_enable_ = enable != 0;
    }
    ESP_LOGI(TAG, "pov swing axis=%d invert=%d enable=%d", swing_axis_, swing_invert_ ? 1 : 0,
             swing_enable_ ? 1 : 0);
    return true;
}

bool PovEngine::SetTrigger(int enable, int axis, int min_dps, int profile) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (axis >= 0) {
        if (axis > 3) {
            return false;
        }
        swing_axis_ = axis;
    }
    if (min_dps > 0) {
        trigger_min_dps_ = std::max(10, std::min(200, min_dps));
    }
    if (profile >= 0) {
        trigger_profile_ = (profile != 0) ? 1 : 0;
        scan_iv_count_ = 0;  /* 下一帧起帧时重建 */
    }
    if (enable >= 0) {
        trigger_enable_ = enable != 0;
    }
    if (!trigger_enable_) {
        scanning_ = false;
        trigger_armed_ = false;
        trigger_dir_ = 0;
        strip_blanked_ = false;
        trigger_interval_us_ = 0;
        scan_iv_count_ = 0;
    }
    ESP_LOGI(TAG, "pov trigger enable=%d axis=%d min_dps=%d profile=%d", trigger_enable_ ? 1 : 0,
             swing_axis_, trigger_min_dps_, trigger_profile_);
    return true;
}

void PovEngine::BuildScanProfileLocked() {
    const int64_t base_us = (trigger_interval_us_ > 0)
                                ? trigger_interval_us_
                                : static_cast<int64_t>(interval_ms_) * 1000;
    ComputeScanProfile(cols_, base_us, trigger_profile_, scan_iv_us_, &scan_iv_count_);
}

void PovEngine::SampleSwingLocked() {
#if DEEP_DOG_IMU_ENABLE
    if (!swing_enable_) {
        return;
    }
    DeepDogImuSwitch* sw = imu_switch_.load();
    if (!sw) {
        return;
    }
    DeepDogImuRawData raw{};
    bool ok = false;
    sw->GetLatest(&raw, &ok);
    if (!ok) {
        return;
    }
    last_gyro_[0] = raw.gyro_x;
    last_gyro_[1] = raw.gyro_y;
    last_gyro_[2] = raw.gyro_z;

    int axis = swing_axis_;
    float g = 0.0f;
    if (axis == 1) {
        g = raw.gyro_x;
    } else if (axis == 2) {
        g = raw.gyro_y;
    } else if (axis == 3) {
        g = raw.gyro_z;
    } else {
        const float ax = fabsf(raw.gyro_x);
        const float ay = fabsf(raw.gyro_y);
        const float az = fabsf(raw.gyro_z);
        if (ax >= ay && ax >= az) {
            axis = 1;
            g = raw.gyro_x;
        } else if (ay >= az) {
            axis = 2;
            g = raw.gyro_y;
        } else {
            axis = 3;
            g = raw.gyro_z;
        }
    }

    if (fabsf(g) < static_cast<float>(DEEP_DOG_POV_SWING_THRESHOLD_DPS)) {
        return;
    }
    bool reverse = g < 0.0f;
    if (swing_invert_) {
        reverse = !reverse;
    }
    const bool changed = (reverse != pending_swing_reverse_);
    pending_swing_reverse_ = reverse;
    const uint32_t now = NowMs();
    if (changed || now - last_swing_log_ms_ >= 500) {
        last_swing_log_ms_ = now;
        ESP_LOGI(TAG, "pov swing gyro=(%d,%d,%d)dps axis=%d g=%d reverse=%d",
                 static_cast<int>(raw.gyro_x), static_cast<int>(raw.gyro_y),
                 static_cast<int>(raw.gyro_z), axis, static_cast<int>(g), reverse ? 1 : 0);
    }
#endif
}

bool PovEngine::PollTriggerLocked(int64_t now_us, bool* start_new) {
    if (start_new) {
        *start_new = false;
    }
#if DEEP_DOG_IMU_ENABLE
    DeepDogImuSwitch* sw = imu_switch_.load();
    if (!sw) {
        return false;
    }
    DeepDogImuRawData raw{};
    bool ok = false;
    sw->GetLatest(&raw, &ok);
    if (!ok) {
        if (trigger_noimu_us_ == 0) {
            trigger_noimu_us_ = now_us;
        }
        return false;
    }
    trigger_noimu_us_ = 0;
    int axis = swing_axis_;
    float g = 0.0f;
    if (axis == 1) {
        g = raw.gyro_x;
    } else if (axis == 2) {
        g = raw.gyro_y;
    } else if (axis == 3) {
        g = raw.gyro_z;
    } else {
        const float ax = fabsf(raw.gyro_x);
        const float ay = fabsf(raw.gyro_y);
        const float az = fabsf(raw.gyro_z);
        if (ax >= ay && ax >= az) {
            g = raw.gyro_x;
        } else if (ay >= az) {
            g = raw.gyro_y;
        } else {
            g = raw.gyro_z;
        }
    }
    trigger_g_ = static_cast<int>(g);

    if (fabsf(g) < static_cast<float>(trigger_min_dps_)) {
        /* 静止：持续 300ms 后重新武装，保证「停下再挥」第一下也能起帧；
         * 挥动途中的短暂过零不重置，避免破坏半周期测量。 */
        if (trigger_armed_) {
            if (trigger_still_us_ == 0) {
                trigger_still_us_ = now_us;
            } else if (now_us - trigger_still_us_ >= 300000) {
                trigger_armed_ = false;
                trigger_dir_ = 0;
                trigger_still_us_ = 0;
            }
        }
        return true;  /* 数据有效但没在挥动：保持状态，等下一次有效采样 */
    }
    trigger_still_us_ = 0;

    int dir = (g >= 0.0f) ? 1 : -1;
    if (swing_invert_) {
        dir = -dir;
    }

    if (!trigger_armed_) {
        /* 从静止开始挥动：第一下也触发一帧 */
        trigger_armed_ = true;
        trigger_dir_ = dir;
        last_reversal_us_ = now_us;
        if (start_new) {
            *start_new = true;
        }
        return true;
    }

    if (dir == trigger_dir_) {
        return true;
    }

    /* 方向翻转（去抖） */
    const int64_t debounce_us = static_cast<int64_t>(DEEP_DOG_POV_TRIGGER_DEBOUNCE_MS) * 1000LL;
    if (last_reversal_us_ > 0 && now_us - last_reversal_us_ < debounce_us) {
        return true;
    }

    if (last_reversal_us_ > 0) {
        const int64_t hp = now_us - last_reversal_us_;
        if (hp > 60000 && hp < 3000000) {
            half_period_us_ = (half_period_us_ > 0) ? (half_period_us_ * 7 + hp * 3) / 10 : hp;
            const int cols = std::max(1, cols_);
            int64_t iv = half_period_us_ * DEEP_DOG_POV_TRIGGER_SPAN_PERCENT / 100 / cols;
            const int64_t min_iv = strip2_ ? 6000 : 2000;
            if (iv < min_iv) {
                iv = min_iv;
            }
            if (iv > 20000) {
                iv = 20000;
            }
            trigger_interval_us_ = iv;
        }
    }
    last_reversal_us_ = now_us;
    trigger_dir_ = dir;
    if (start_new) {
        *start_new = true;
    }
    return true;
#else
    (void)now_us;
    return false;
#endif
}

bool PovEngine::ShowText(const std::string& text) {
    std::string clean;
    const int max_chars = std::max(1, std::min(DEEP_DOG_POV_TEXT_MAX_CHARS, cols_ / pov_font::kCellW));
    for (char c : text) {
        if (static_cast<int>(clean.size()) >= max_chars) {
            break;
        }
        clean.push_back(static_cast<char>(toupper(static_cast<unsigned char>(c))));
    }
    if (clean.empty()) {
        return false;
    }
    std::lock_guard<std::mutex> lk(mutex_);
    mode_ = PovMode::kText;
    text_cycle_ = false;
    text_ = clean;
    win_anim_ = false;
    RebuildFrameLocked();
    last_content_ms_ = NowMs();
    return true;
}

bool PovEngine::ShowIcon(const std::string& name) {
    if (!pov_icons::Known(name.c_str())) {
        std::lock_guard<std::mutex> lk(mutex_);
        last_error_ = "E_ICON_NAME";
        return false;
    }
    std::lock_guard<std::mutex> lk(mutex_);
    mode_ = PovMode::kImage;
    image_kind_ = ImageKind::kIcon;
    icon_name_ = name;
    win_anim_ = false;
    last_error_.clear();
    RebuildFrameLocked();
    return true;
}

bool PovEngine::ShowBitmap(const std::string& hex) {
    std::lock_guard<std::mutex> lk(mutex_);
    const auto rc = pov_bitmap::DecodeHex(hex.c_str(), hex.size(), frame_, rows_, cols_);
    if (rc != pov_bitmap::Result::kOk) {
        last_error_ = pov_bitmap::ErrorCode(rc);
        return false;
    }
    last_error_.clear();
    mode_ = PovMode::kImage;
    image_kind_ = ImageKind::kBitmap;
    win_anim_ = false;
    return true;
}

std::string PovEngine::LastError() const {
    std::lock_guard<std::mutex> lk(mutex_);
    return last_error_;
}

void PovEngine::RebuildFrameLocked() {
    if (mode_ == PovMode::kImage && image_kind_ == ImageKind::kBitmap) {
        return;
    }
    memset(frame_, 0, sizeof(frame_));
    pal_.n = 0;
    pal_.c[0] = {0, 0, 0};
    pal_.n = 1;

    switch (mode_) {
        case PovMode::kText: {
            if (text_cycle_) {
                static const char kSeq[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
                const int n = static_cast<int>(sizeof(kSeq)) - 1;
                char one[2] = {kSeq[seq_index_ % n], '\0'};
                pov_font::RenderText(one, frame_, rows_, cols_, row_offset_, 1);
            } else {
                pov_font::RenderText(text_.c_str(), frame_, rows_, cols_, row_offset_, 1);
            }
            break;
        }
        case PovMode::kClock: {
            char buf[16];
            FillClock(buf, sizeof(buf));
            pov_font::RenderText(buf, frame_, rows_, cols_, row_offset_, 1);
            /* 按实际排版算出冒号所在的列区间，供互补色渲染使用 */
            clock_colon_x_[0] = clock_colon_x_[1] = -1;
            int n = static_cast<int>(strlen(buf));
            const int max_by_cols = cols_ / pov_font::kCellW;
            if (n > max_by_cols) {
                n = max_by_cols;
            }
            if (n > DEEP_DOG_POV_TEXT_MAX_CHARS) {
                n = DEEP_DOG_POV_TEXT_MAX_CHARS;
            }
            int start = (cols_ - n * pov_font::kCellW) / 2;
            if (start < 0) {
                start = 0;
            }
            int slot = 0;
            for (int i = 0; i < n && slot < 2; ++i) {
                if (buf[i] == ':') {
                    clock_colon_x_[slot++] = start + i * pov_font::kCellW;
                }
            }
            break;
        }
        case PovMode::kWords: {
            /* 猜单词：只显示英文（中文由 AI 语音讲解） */
            pov_font::RenderText(word_game_.Word(), frame_, rows_, cols_, row_offset_, 1);
            break;
        }
        case PovMode::kSpeak: {
            /* 英文跟读：显示当前页 */
            if (speak_pages_.empty()) {
                pov_font::RenderText("READY", frame_, rows_, cols_, row_offset_, 1);
            } else {
                const int idx = speak_page_index_ % static_cast<int>(speak_pages_.size());
                pov_font::RenderText(speak_pages_[idx].c_str(), frame_, rows_, cols_, row_offset_, 1);
            }
            break;
        }
        case PovMode::kFace: {
            const int face_size = std::min(DEEP_DOG_POV_FACE_SIZE, std::min(rows_, cols_));
            const int fx = (cols_ - face_size) / 2;
            pov_icons::RenderFaceAt(
                static_cast<pov_icons::Face>(face_index_ % static_cast<int>(pov_icons::Face::kCount)),
                frame_, rows_, cols_, fx, 0, face_size, face_size, &pal_);
            break;
        }
        case PovMode::kImage:
            if (image_kind_ == ImageKind::kIcon) {
                if (!pov_icons::Render(icon_name_.c_str(), frame_, rows_, cols_, &pal_)) {
                    pov_icons::Render("smiley", frame_, rows_, cols_, &pal_);
                }
            } else if (image_kind_ == ImageKind::kFireworks) {
                pov_icons::RenderFireworks(firework_phase_ < 0 ? 0 : firework_phase_, frame_, rows_,
                                           cols_, &pal_);
            }
            break;
        default:
            break;
    }
}

void PovEngine::UpdateContentLocked(uint32_t now_ms, std::string* announce) {
    now_ms_ = now_ms;
    /* 判分图标到期：恢复原模式 */
    if (judge_until_ms_ > 0 && static_cast<int32_t>(now_ms - judge_until_ms_) >= 0) {
        judge_until_ms_ = 0;
        mode_ = judge_prev_mode_;
        RebuildFrameLocked();
    }
    if (win_anim_) {
        if (static_cast<int32_t>(now_ms - win_start_ms_) >= DEEP_DOG_POV_WIN_ANIM_MS) {
            win_anim_ = false;
            mode_ = PovMode::kImage;
            image_kind_ = ImageKind::kIcon;
            icon_name_ = "trophy";
            RebuildFrameLocked();
        } else {
            mode_ = PovMode::kImage;
            const int phase = static_cast<int>((now_ms - win_start_ms_) / 250);
            if (image_kind_ != ImageKind::kFireworks || phase != firework_phase_) {
                image_kind_ = ImageKind::kFireworks;
                firework_phase_ = phase;
                memset(frame_, 0, sizeof(frame_));
                pal_.n = 0;
                pal_.c[0] = {0, 0, 0};
                pal_.n = 1;
                pov_icons::RenderFireworks(phase & 3, frame_, rows_, cols_, &pal_);
            }
        }
        return;
    }

    if (mode_ == PovMode::kGame) {
        game_.Update(now_ms);
        return;
    }
    if (mode_ == PovMode::kText && text_cycle_) {
        if (static_cast<int32_t>(now_ms - last_content_ms_) >= DEEP_DOG_POV_CHAR_HOLD_MS) {
            last_content_ms_ = now_ms;
            seq_index_ = (seq_index_ + 1) % 36;
            RebuildFrameLocked();
        }
    } else if (mode_ == PovMode::kClock) {
        const int sec = static_cast<int>(now_ms / 1000);
        if (sec != last_clock_sec_) {
            last_clock_sec_ = sec;
            RebuildFrameLocked();
        }
    } else if (mode_ == PovMode::kFace) {
        if (static_cast<int32_t>(now_ms - last_content_ms_) >= DEEP_DOG_POV_FACE_HOLD_MS) {
            last_content_ms_ = now_ms;
            face_index_ = (face_index_ + 1) % static_cast<int>(pov_icons::Face::kCount);
            RebuildFrameLocked();
        }
    } else if (mode_ == PovMode::kWords) {
        /* 对/错灯效到期后熄灭 */
        if (word_flash_kind_ != 0 && static_cast<int32_t>(now_ms - word_flash_until_ms_) >= 0) {
            word_flash_kind_ = 0;
        }
    } else if (mode_ == PovMode::kSpeak) {
        AdvanceSpeakPageLocked(now_ms);
    }
}

void PovEngine::StartWinLocked(uint32_t now_ms) {
    mode_ = PovMode::kGame;
    win_anim_ = true;
    lose_anim_ = false;
    win_start_ms_ = now_ms;
}

void PovEngine::RenderColumnLocked(int col, StripColor* out) {
    const uint32_t now = now_ms_;
    const int scale = level_ * brightness_cap_ / DEEP_DOG_POV_MAX_BRIGHTNESS_LEVEL;
    const bool rainbow = (color_mode_ == PovColorMode::kRainbow);
    /* 挥动类：色相随列（一次挥动一道彩虹弧）；静态类：走 SlowRainbow 渐变
     * POV-09：dot/surface 归入静态类——按列取色时静止不动会把同一颗灯每帧换 64 次色（“一闪一闪”）。 */
    const bool rainbow_swept =
        rainbow && (mode_ == PovMode::kText || mode_ == PovMode::kClock ||
                    mode_ == PovMode::kWords || mode_ == PovMode::kSpeak ||
                    mode_ == PovMode::kImage);
    const bool rainbow_static =
        rainbow && (mode_ == PovMode::kSolid || mode_ == PovMode::kBreathe ||
                    mode_ == PovMode::kMarquee || mode_ == PovMode::kDot ||
                    mode_ == PovMode::kSurface);
    PovRgb base = color_;
    if (rainbow_swept) {
        base = PovHsvToRgb(cols_ > 0 ? (360.0f * col / cols_) : 0.0f, 1.0f, 1.0f);
    }

    int flash_pos = -1;
    const bool flash = game_.HitFlash(now, &flash_pos);

    for (int iy = 0; iy < rows_; ++iy) {
        PovRgb px{0, 0, 0};
        PovRgb px_base = base;
        if (rainbow_static) {
            px_base = SlowRainbow(iy, rows_, now);
        }
        switch (mode_) {
            case PovMode::kDot:
                if (iy == 0) {
                    px = px_base;
                }
                break;
            case PovMode::kSurface:
                if (iy < band_len_) {
                    px = px_base;
                }
                break;
            case PovMode::kText:
            case PovMode::kClock:
            case PovMode::kWords:
            case PovMode::kSpeak: {
                if (frame_[iy * kStride + col] != 0) {
                    px = px_base;
                    /* 时钟冒号用互补色区分，一眼看清（冒号列区间在重建帧时算好） */
                    if (mode_ == PovMode::kClock) {
                        for (int k = 0; k < 2 && clock_colon_x_[k] >= 0; ++k) {
                            if (col >= clock_colon_x_[k] &&
                                col < clock_colon_x_[k] + pov_font::kCellW) {
                                px = ContrastColor(px_base);
                                break;
                            }
                        }
                    }
                    /* 猜单词对/错反馈：整幅字用绿/红闪烁覆盖 */
                    if (mode_ == PovMode::kWords && word_flash_kind_ != 0) {
                        const uint32_t period = (word_flash_kind_ == 1) ? 150u
                                                : (word_flash_kind_ == 2) ? 100u : 300u;
                        if (((now / period) & 1u) != 0) {
                            px = (word_flash_kind_ == 1) ? PovRgb{0, 255, 0} : PovRgb{255, 0, 0};
                        }
                    }
                }
                break;
            }
            case PovMode::kImage: {
                const uint8_t idx = frame_[iy * kStride + col];
                if (idx != 0) {
                    if (image_kind_ == ImageKind::kBitmap || idx >= pal_.n) {
                        px = px_base;
                    } else {
                        px = pal_.c[idx];
                    }
                }
                break;
            }
            case PovMode::kFace: {
                const uint8_t idx = frame_[iy * kStride + col];
                if (idx != 0 && idx < pal_.n) {
                    px = pal_.c[idx];
                }
                break;
            }
            case PovMode::kSound: {
                /* 识音亮灯：点亮灯数 = 平滑后的 sound_lit_
                 * 方向（POV-09）：灯珠数据入口在近端（LED0，竖起来的下端）。
                 * flip_rows=1 时逻辑 row0→物理 LED63，故“物理近端先亮”取逻辑 rows-lit..rows-1。 */
                const int lit = std::min(rows_, std::max(0, static_cast<int>(sound_lit_ + 0.5f)));
                const int lit_begin = flip_rows_ ? (rows_ - lit) : 0;
                const int lit_end = flip_rows_ ? rows_ : lit;
                if (iy >= lit_begin && iy < lit_end) {
                    /* 七彩：沿灯带渐变 + 按 SOUND_RAINBOW_FLOW_DEG_PER_SEC 随时间流动 */
                    px = rainbow
                             ? PovHsvToRgb(360.0f * static_cast<float>(iy) /
                                                   static_cast<float>(std::max(1, rows_)) +
                                               static_cast<float>(now) *
                                                   static_cast<float>(
                                                       DEEP_DOG_POV_SOUND_RAINBOW_FLOW_DEG_PER_SEC) /
                                                   1000.0f,
                                           1.0f, 1.0f)
                             : color_;
                }
                break;
            }
            case PovMode::kFlow: {
                /* 双向流星：两颗彗星头从两端对称滑向中间，尾迹渐隐 */
                const float period = static_cast<float>(DEEP_DOG_POV_FLOW_PERIOD_MS);
                const float t = static_cast<float>(now % static_cast<uint32_t>(period)) / period;
                const float tri = (t < 0.5f) ? (t * 2.0f) : (2.0f - t * 2.0f);
                const float half = static_cast<float>(rows_ - 1) * 0.5f;
                const float head_d = half * (1.0f - tri);   /* 距中心的头部半径 */
                const float d = fabsf(static_cast<float>(iy) - half);
                const float trail = static_cast<float>(DEEP_DOG_POV_FLOW_TRAIL);
                if (d <= head_d && (head_d - d) < trail) {
                    const float f = 1.0f - (head_d - d) / trail;
                    PovRgb c = rainbow
                                   ? PovHsvToRgb(static_cast<float>((now / 12) % 360) +
                                                     (head_d - d) * 4.0f,
                                                 1.0f, 1.0f)
                                   : color_;
                    px = {static_cast<uint8_t>(c.r * f + 0.5f),
                          static_cast<uint8_t>(c.g * f + 0.5f),
                          static_cast<uint8_t>(c.b * f + 0.5f)};
                }
                break;
            }
            case PovMode::kSparkle: {
                /* 星光闪烁：固定星点按各自相位 sin^3 脉冲 */
                for (int k = 0; k < DEEP_DOG_POV_SPARKLE_COUNT; ++k) {
                    const int pos = (k * 37 + 11) % std::max(1, rows_);
                    if (pos != iy) {
                        continue;
                    }
                    const uint32_t per = 700u + static_cast<uint32_t>(k) * 90u;
                    const uint32_t phase0 = (static_cast<uint32_t>(k) * 331u) % per;
                    const float ph = static_cast<float>((now + phase0) % per) / static_cast<float>(per);
                    const float s = sinf(ph * 3.14159265f);
                    const float f = s * s * s;
                    PovRgb c = rainbow
                                   ? PovHsvToRgb(static_cast<float>((k * 47) % 360), 1.0f, 1.0f)
                                   : color_;
                    px = {static_cast<uint8_t>(c.r * f + 0.5f),
                          static_cast<uint8_t>(c.g * f + 0.5f),
                          static_cast<uint8_t>(c.b * f + 0.5f)};
                    break;
                }
                break;
            }
            case PovMode::kShow: {
                /* 动感秀（POV-09）：6 种 1 维动感效果，每 SHOW_SEG_MS 轮换；set_show 可固定 */
                const int n_eff = DEEP_DOG_POV_SHOW_EFFECT_COUNT;
                const uint32_t show_base =
                    (show_start_ms_ != 0 && now >= show_start_ms_) ? (now - show_start_ms_) : now;
                const int eff = (show_effect_ >= 0)
                                    ? std::min(show_effect_, n_eff - 1)
                                    : static_cast<int>((show_base / DEEP_DOG_POV_SHOW_SEG_MS) %
                                                       static_cast<uint32_t>(n_eff));
                const float rows_f = static_cast<float>(std::max(1, rows_));
                const float mid = (rows_f - 1.0f) * 0.5f;
                const float y = static_cast<float>(iy);
                float acc_r = 0.0f, acc_g = 0.0f, acc_b = 0.0f;
                auto add = [&](float hue, float f) {
                    if (f <= 0.0f) {
                        return;
                    }
                    const PovRgb c = rainbow ? PovHsvToRgb(hue, 1.0f, 1.0f) : color_;
                    acc_r += static_cast<float>(c.r) * f;
                    acc_g += static_cast<float>(c.g) * f;
                    acc_b += static_cast<float>(c.b) * f;
                };
                switch (eff) {
                    case 0: { /* 彩虹行波 */
                        const float t = static_cast<float>(now % 20000u) / 20000.0f;
                        const float hue = fmodf(3.0f * y + 360.0f * t, 360.0f);
                        const float br = 0.72f + 0.28f * sinf(6.2831853f * (t * 3.0f + y / rows_f));
                        add(hue, br);
                        break;
                    }
                    case 1: { /* 心跳扩散 */
                        const uint32_t beat_ms = 667; /* 90BPM */
                        const float ph = static_cast<float>(now % beat_ms) /
                                         static_cast<float>(beat_ms);
                        const float radius = ph * (mid + 1.0f);
                        const float dd = fabsf(fabsf(y - mid) - radius);
                        const float f = expf(-dd * dd / 2.0f);
                        const float hue =
                            fmodf(static_cast<float>((now / beat_ms) % 9u) * 40.0f, 360.0f);
                        add(hue, 0.08f + 0.92f * f);
                        break;
                    }
                    case 2: { /* 对撞火花 */
                        const uint32_t cycle = 1800;
                        const uint32_t tt = now % cycle;
                        if (tt < 1400) {
                            const float p = static_cast<float>(tt) / 1400.0f;
                            const float head = p * (mid + 1.0f);
                            const float dd = fabsf(fabsf(y - mid) - head);
                            const float f = expf(-dd * dd / 1.4f);
                            add(fmodf(static_cast<float>(now / 6), 360.0f), f);
                        } else {
                            const float f = 1.0f - static_cast<float>(tt - 1400) / 400.0f;
                            acc_r += 255.0f * f;
                            acc_g += 235.0f * f;
                            acc_b += 190.0f * f;
                        }
                        break;
                    }
                    case 3: { /* 双向旋涡 */
                        const float t = static_cast<float>(now % 2400u) / 2400.0f;
                        const float p1 = fmodf(t * 2.0f, 1.0f) * rows_f;
                        const float p2 = fmodf(2.0f - t * 2.0f, 1.0f) * rows_f;
                        auto band = [&](float pos) {
                            const float dd = fabsf(y - pos);
                            return std::max(0.0f, 1.0f - dd / 8.0f);
                        };
                        const float f = std::min(1.0f, band(p1) + band(p2));
                        add(fmodf(y * 6.0f + static_cast<float>(now / 8), 360.0f), f);
                        break;
                    }
                    case 4: { /* 流星雨 */
                        for (int k = 0; k < 8; ++k) {
                            const uint32_t per = 900u + static_cast<uint32_t>(k) * 130u;
                            const uint32_t phase = (static_cast<uint32_t>(k) * 271u) % per;
                            const float ph = static_cast<float>((now + phase) % per) /
                                             static_cast<float>(per);
                            const float head = ph * (rows_f + 12.0f);
                            const float dd = head - y;
                            if (dd >= 0.0f && dd < 12.0f) {
                                const float f = 1.0f - dd / 12.0f;
                                add(fmodf(static_cast<float>(k) * 47.0f +
                                              static_cast<float>(now / 16),
                                          360.0f),
                                    f * f);
                            }
                        }
                        break;
                    }
                    case 5: { /* 呼吸虹彩 */
                        const float t = static_cast<float>(now % 3000u) / 3000.0f;
                        const float breathe = 0.25f + 0.75f * (0.5f - 0.5f * cosf(t * 6.2831853f));
                        const float spot =
                            fmodf(static_cast<float>(now % 6000u) / 6000.0f * (rows_f + 16.0f),
                                  rows_f + 16.0f) -
                            8.0f;
                        const float dd = fabsf(y - spot);
                        const float glow = std::max(0.0f, 1.0f - dd / 10.0f);
                        const float hue = fmodf(y * 5.0f + static_cast<float>(now / 25), 360.0f);
                        add(hue, breathe * (0.55f + 0.45f * glow));
                        break;
                    }
                    case 6: { /* 追逐流光：3 个等间距亮点沿整条循环追逐 */
                        const float seg = rows_f / 3.0f;
                        const float head =
                            fmodf(static_cast<float>(now % 2400u) / 2400.0f * rows_f, rows_f);
                        for (int k = 0; k < 3; ++k) {
                            const float hp = fmodf(head + seg * static_cast<float>(k), rows_f);
                            float dd = fabsf(y - hp);
                            if (dd > rows_f * 0.5f) {
                                dd = rows_f - dd; /* 首尾环绕 */
                            }
                            const float f = std::max(0.0f, 1.0f - dd / 6.0f);
                            if (f > 0.0f) {
                                add(fmodf(hp * 5.0f + static_cast<float>(now / 20), 360.0f), f);
                            }
                        }
                        break;
                    }
                    case 7: { /* 彗星往返：单头三角波 + 18 颗长尾 */
                        const uint32_t per = 2600;
                        const float t = static_cast<float>(now % per) / static_cast<float>(per);
                        const float tri = (t < 0.5f) ? (t * 2.0f) : (2.0f - t * 2.0f);
                        const float head = tri * (rows_f - 1.0f);
                        const float dir = (t < 0.5f) ? 1.0f : -1.0f;
                        const float dd = (head - y) * dir; /* 头后方的距离 >0 */
                        if (dd >= 0.0f && dd < 18.0f) {
                            const float f = powf(1.0f - dd / 18.0f, 2.0f);
                            add(fmodf(head * 2.0f + static_cast<float>(now / 30), 360.0f), f);
                        }
                        break;
                    }
                    case 8: { /* 心跳涟漪：从中点向两端扩散的亮环 */
                        const uint32_t per = 1600;
                        const float ph = static_cast<float>(now % per) / static_cast<float>(per);
                        const float radius = ph * (mid + 5.0f);
                        const float dd = fabsf(fabsf(y - mid) - radius);
                        const float f = expf(-dd * dd / 3.0f) * (1.0f - 0.55f * ph);
                        add(fmodf(200.0f + static_cast<float>(now / 25), 360.0f), f);
                        break;
                    }
                    case 9: { /* 萤火虫：8 个暖黄光点慢漂移 + 独立呼吸 */
                        for (int k = 0; k < 8; ++k) {
                            const uint32_t per = 1800u + static_cast<uint32_t>(k) * 230u;
                            const uint32_t ph0 = (static_cast<uint32_t>(k) * 577u) % per;
                            const float ph = static_cast<float>((now + ph0) % per) /
                                             static_cast<float>(per);
                            const int pos = static_cast<int>(fmodf(
                                static_cast<float>(k * 9) + ph * (rows_f - 1.0f), rows_f));
                            if (pos != iy) {
                                continue;
                            }
                            const float f = 0.25f + 0.75f * (0.5f - 0.5f * cosf(ph * 6.2831853f));
                            acc_r += 255.0f * f;
                            acc_g += 195.0f * f;
                            acc_b += 80.0f * f;
                        }
                        break;
                    }
                    case 10: { /* 剧院跑灯：3 亮 5 灭，每 120ms 走一格 */
                        const int step = static_cast<int>((now / 120u) % 8u);
                        if (((iy - step + rows_) % 8) < 3) {
                            add(fmodf(static_cast<float>(now / 18), 360.0f), 1.0f);
                        }
                        break;
                    }
                    case 11: { /* 闪电：周期性冷白闪 + 随机分段微亮 */
                        const uint32_t cycle = 3200;
                        const uint32_t tt = now % cycle;
                        if (tt < 120) {
                            const float f = 1.0f - static_cast<float>(tt) / 120.0f;
                            acc_r += 235.0f * f;
                            acc_g += 240.0f * f;
                            acc_b += 255.0f * f;
                        } else {
                            const int seg = iy / 8;
                            const uint32_t seed = (now / cycle) * 2654435761u +
                                                  static_cast<uint32_t>(seg) * 97u;
                            if (((seed >> 13) & 7u) == 0u) {
                                const float glow = 0.5f + 0.5f * sinf(
                                    static_cast<float>(now % 500u) / 500.0f * 6.2831853f);
                                add(fmodf(static_cast<float>(seed >> 5), 360.0f),
                                    0.12f + 0.12f * glow);
                            }
                        }
                        break;
                    }
                    default:
                        break;
                }
                auto clamp8 = [](float v) {
                    return static_cast<uint8_t>(std::max(0.0f, std::min(255.0f, v)));
                };
                px = {clamp8(acc_r), clamp8(acc_g), clamp8(acc_b)};
                break;
            }
            case PovMode::kBreathe: {
                const float ph = static_cast<float>(now % DEEP_DOG_POV_BREATHE_PERIOD_MS) /
                                 static_cast<float>(DEEP_DOG_POV_BREATHE_PERIOD_MS);
                const float f = 0.5f - 0.5f * cosf(ph * 6.2831853f);
                px = {static_cast<uint8_t>(px_base.r * f), static_cast<uint8_t>(px_base.g * f),
                      static_cast<uint8_t>(px_base.b * f)};
                break;
            }
            case PovMode::kMarquee: {
                const int pos = static_cast<int>((now / DEEP_DOG_POV_MARQUEE_STEP_MS) % rows_);
                if (((iy - pos + rows_) % rows_) < band_len_) {
                    px = px_base;
                }
                break;
            }
            case PovMode::kSolid:
                px = px_base;
                break;
            case PovMode::kGame: {
                /* 静态一维场：无视 col，整条灯珠 = 游戏场地（1 灯 = 1 球） */
                if (win_anim_) {
                    const int ci = (iy / 3 + static_cast<int>(now / 120)) % DEEP_DOG_POV_GAME_COLOR_COUNT;
                    px = kPovColors[ci].rgb;
                    break;
                }
                if (lose_anim_) {
                    px = ((now / 200) & 1u) ? PovRgb{255, 0, 0} : PovRgb{0, 0, 0};
                    break;
                }
                for (const auto& b : game_.Balls()) {
                    if (b.pos == iy) {
                        const uint8_t ci =
                            (b.stacked && ((now / 300) & 1u) != 0) ? b.c2 : b.c1;
                        if (ci < kPovColorCount) {
                            px = kPovColors[ci].rgb;
                        }
                        break;
                    }
                }
                if (game_.ShotActive() && game_.ShotPos() == iy) {
                    const uint8_t ci = game_.ShotColor();
                    if (ci < kPovColorCount) {
                        px = kPovColors[ci].rgb;
                    }
                }
                if (flash && flash_pos == iy) {
                    px = {255, 255, 255};
                }
                break;
            }
            case PovMode::kOff:
            default:
                break;
        }

        const int dst = flip_rows_ ? (rows_ - 1 - iy) : iy;
        out[dst] = {ScaleByte(px.r, scale), ScaleByte(px.g, scale), ScaleByte(px.b, scale)};
    }
}

void PovEngine::GameStart(int total, int speed) {
    std::lock_guard<std::mutex> lk(mutex_);
    mode_ = PovMode::kGame;
    image_kind_ = ImageKind::kNone;
    win_anim_ = false;
    win_announced_ = false;
    lose_anim_ = false;
    lose_done_ = false;
    scanning_ = false;
    trigger_armed_ = false;
    strip_blanked_ = false;
    game_.SetField(rows_);
    game_.Start(total, speed, NowMs());
    ESP_LOGI(TAG, "pov game start total=%d speed=%d", game_.Total(), game_.Speed());
}

void PovEngine::GameStop() {
    std::lock_guard<std::mutex> lk(mutex_);
    game_.Stop();
    win_anim_ = false;
    lose_anim_ = false;
    lose_done_ = false;
    mode_ = PovMode::kSolid;
    ESP_LOGI(TAG, "pov game stop");
}

void PovEngine::ToggleGame() {
    bool active;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        active = game_.Active();
    }
    if (active) {
        GameStop();
    } else {
        GameStart(DEEP_DOG_POV_GAME_DEFAULT_TOTAL, 3);
    }
}

bool PovEngine::GameSetSpeed(int level) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (level < 1 || level > 5) {
        return false;
    }
    game_.SetSpeed(level);
    return true;
}

std::string PovEngine::GameShoot(const std::string& color) {
    const int ci = PovColorIndexFromName(color.c_str());
    if (ci < 0 || ci >= DEEP_DOG_POV_GAME_COLOR_COUNT) {
        return "{\"result\":\"error\",\"message\":\"E_COLOR\"}";
    }
    std::lock_guard<std::mutex> lk(mutex_);
    const PovGame::ShotResult r = game_.Shoot(ci, NowMs());
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{\"result\":\"error\"}";
    }
    cJSON_AddStringToObject(root, "result", r.result);
    cJSON_AddNumberToObject(root, "cleared", r.cleared);
    cJSON_AddNumberToObject(root, "total", r.total);
    cJSON_AddNumberToObject(root, "left", r.left);
    cJSON_AddBoolToObject(root, "won", game_.Won());
    const std::string json = DumpJson(root);
    return json.empty() ? "{\"result\":\"error\"}" : json;
}

/* ---------------- 教学模式（POV-06） ---------------- */

void PovEngine::SyncWordDisplayLocked() {
    RebuildFrameLocked();
}

std::string PovEngine::WordStart() {
    std::lock_guard<std::mutex> lk(mutex_);
    word_game_.Start(NowMs());
    mode_ = PovMode::kWords;
    win_anim_ = false;
    lose_anim_ = false;
    judge_until_ms_ = 0;
    word_flash_kind_ = 0;
    SyncWordDisplayLocked();
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    AddWordToJson(root, word_game_, true);
    return DumpJson(root);
}

std::string PovEngine::WordAnswer(bool correct) {
    std::lock_guard<std::mutex> lk(mutex_);
    const PovWordGame::Result r = word_game_.Answer(correct);
    if (word_game_.Active()) {
        const uint32_t now = NowMs();
        mode_ = PovMode::kWords;
        judge_until_ms_ = 0;
        if (strcmp(r.result, "next") == 0) {
            word_flash_kind_ = 1;
            word_flash_until_ms_ = now + DEEP_DOG_POV_WORD_FLASH_OK_MS;
        } else if (strcmp(r.result, "reveal") == 0) {
            word_flash_kind_ = 3;
            word_flash_until_ms_ = now + DEEP_DOG_POV_WORD_FLASH_REVEAL_MS;
        } else if (strcmp(r.result, "retry") == 0) {
            word_flash_kind_ = 2;
            word_flash_until_ms_ = now + DEEP_DOG_POV_WORD_FLASH_ERR_MS;
        }
        SyncWordDisplayLocked();
    }
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON_AddStringToObject(root, "result", r.result);
    AddWordToJson(root, word_game_, true);
    return DumpJson(root);
}

std::string PovEngine::WordNext() {
    std::lock_guard<std::mutex> lk(mutex_);
    const PovWordGame::Result r = word_game_.Next();
    if (word_game_.Active()) {
        mode_ = PovMode::kWords;
        word_flash_kind_ = 0;
        judge_until_ms_ = 0;
        SyncWordDisplayLocked();
    }
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON_AddStringToObject(root, "result", r.result);
    AddWordToJson(root, word_game_, true);
    return DumpJson(root);
}

std::string PovEngine::WordStatusJson() const {
    std::lock_guard<std::mutex> lk(mutex_);
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON* o = cJSON_CreateObject();
    if (!o) {
        cJSON_Delete(root);
        return "{}";
    }
    AddWordToJson(o, word_game_, word_game_.Revealed());
    cJSON_AddItemToObject(root, "word", o);
    return DumpJson(root);
}

bool PovEngine::WordStop() {
    std::lock_guard<std::mutex> lk(mutex_);
    word_game_.Stop();
    word_flash_kind_ = 0;
    return true;
}

std::string PovEngine::ShowWords(const std::string& text, int page_ms) {
    int max_chars;
    {
        std::lock_guard<std::mutex> lk(mutex_);
        max_chars = std::max(1, std::min(DEEP_DOG_POV_TEXT_MAX_CHARS, cols_ / pov_font::kCellW));
    }
    std::vector<std::string> pages;
    std::string cur;
    std::string word;
    auto flush_word = [&]() {
        if (word.empty()) {
            return;
        }
        if (static_cast<int>(word.size()) > max_chars) {
            for (size_t i = 0; i < word.size(); i += max_chars) {
                pages.push_back(word.substr(i, max_chars));
            }
        } else if (static_cast<int>(cur.size() + (cur.empty() ? 0 : 1) + word.size()) <=
                   max_chars) {
            if (!cur.empty()) {
                cur.push_back(' ');
            }
            cur += word;
        } else {
            if (!cur.empty()) {
                pages.push_back(cur);
            }
            cur = word;
        }
        word.clear();
    };
    for (char c : text) {
        const unsigned char uc = static_cast<unsigned char>(toupper(static_cast<unsigned char>(c)));
        if ((uc >= 'A' && uc <= 'Z') || (uc >= '0' && uc <= '9')) {
            word.push_back(static_cast<char>(uc));
        } else {
            flush_word();
        }
    }
    flush_word();
    if (!cur.empty()) {
        pages.push_back(cur);
    }
    if (pages.empty()) {
        return "{\"pages\":0,\"page_ms\":0}";
    }

    std::lock_guard<std::mutex> lk(mutex_);
    speak_pages_ = pages;
    speak_page_index_ = 0;
    speak_page_ms_ = std::max(400, std::min(5000, page_ms));
    speak_page_start_ms_ = NowMs();
    mode_ = PovMode::kSpeak;
    win_anim_ = false;
    lose_anim_ = false;
    judge_until_ms_ = 0;
    RebuildFrameLocked();
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON_AddNumberToObject(root, "pages", static_cast<int>(speak_pages_.size()));
    cJSON_AddNumberToObject(root, "page_ms", speak_page_ms_);
    return DumpJson(root);
}

bool PovEngine::ShowJudge(bool ok) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (judge_until_ms_ == 0) {
        judge_prev_mode_ = mode_;
    }
    mode_ = PovMode::kImage;
    image_kind_ = ImageKind::kIcon;
    icon_name_ = ok ? "check" : "cross";
    win_anim_ = false;
    lose_anim_ = false;
    judge_until_ms_ = NowMs() + DEEP_DOG_POV_JUDGE_MS;
    RebuildFrameLocked();
    return true;
}

void PovEngine::AdvanceSpeakPageLocked(uint32_t now_ms) {
    if (speak_pages_.size() <= 1) {
        return;
    }
    const uint32_t hold = static_cast<uint32_t>(std::max(400, speak_page_ms_));
    if (static_cast<int32_t>(now_ms - speak_page_start_ms_) >= static_cast<int32_t>(hold)) {
        speak_page_start_ms_ = now_ms;
        speak_page_index_ = (speak_page_index_ + 1) % static_cast<int>(speak_pages_.size());
        RebuildFrameLocked();
    }
}

/* ---------------- 识音亮灯（POV-07） ---------------- */

void PovEngine::SetAudioService(AudioService* svc) {
    {
        std::lock_guard<std::mutex> lk(mutex_);
        audio_service_.store(svc);
        /* 绑定时若已在识音模式，补开空闲监听（POV-09） */
        if (svc && mode_ == PovMode::kSound) {
            svc->EnableInputMonitor(true);
            svc->EnableSampleTap(sound_source_ == 1);
        }
    }
}

bool PovEngine::SetSound(int source, int gain) {
    std::lock_guard<std::mutex> lk(mutex_);
    const int prev_source = sound_source_;
    if (source >= 0) {
        sound_source_ = source ? 1 : 0;
    }
    if (gain > 0) {
        sound_gain_ = std::max(50, std::min(300, gain));
    }
    if (sound_source_ != prev_source) {
        sound_lit_ = 0.0f;
        sound_pitch_hz_ = 0;
        pitch_conf_hits_ = 0;
        pitch_last_hz_ = 0;
        pitch_last_us_ = 0;
    }
    if (AudioService* audio = audio_service_.load()) {
        /* 空闲监听：source=0 也要读麦；音高模式额外开采样环 */
        audio->EnableInputMonitor(mode_ == PovMode::kSound);
        audio->EnableSampleTap(mode_ == PovMode::kSound && sound_source_ == 1);
    }
    ESP_LOGI(TAG, "pov sound source=%d gain=%d", sound_source_, sound_gain_);
    return true;
}

void PovEngine::UpdateSoundLocked(uint32_t now_ms) {
    (void)now_ms;
    if (mode_ != PovMode::kSound) {
        return;
    }
    AudioService* audio = audio_service_.load();
    if (!audio) {
        return;
    }
    const int64_t now_us = esp_timer_get_time();
    const int64_t period_us = (sound_source_ == 1) ? 80000 : 20000;
    if (sound_last_us_ != 0 && now_us - sound_last_us_ < period_us) {
        return;
    }
    sound_last_us_ = now_us;

    float target = 0.0f;
    if (sound_source_ == 0) {
        /* 电平新鲜度：超过 SOUND_STALE_MS 无新数据（TTS/无麦）按无声处理，避免冻结 */
        const int64_t level_ms = audio->GetInputLevelMs();
        const int64_t age_ms = now_us / 1000 - level_ms;
        const bool fresh = level_ms > 0 && age_ms <= DEEP_DOG_POV_SOUND_STALE_MS;
        sound_level_ = fresh ? audio->GetInputLevel() : 0;
        target = static_cast<float>(sound_level_) * static_cast<float>(rows_) *
                 static_cast<float>(sound_gain_) / 100.0f / 60.0f;
    } else {
        constexpr int kN = 1024;
        target = 0.0f;
        const int min_lag = std::max(1, 16000 / DEEP_DOG_POV_SOUND_PITCH_MAX_HZ);
        const int max_lag = std::min(kN - 1, 16000 / DEEP_DOG_POV_SOUND_PITCH_MIN_HZ);
        int detected_hz = 0;
        if (max_lag >= min_lag && audio->CopyRecentSamples(pitch_buf_, kN)) {
            float mean = 0.0f;
            for (int i = 0; i < kN; ++i) {
                mean += static_cast<float>(pitch_buf_[i]);
            }
            mean /= static_cast<float>(kN);
            float energy = 0.0f;
            for (int i = 0; i < kN; ++i) {
                const float v = static_cast<float>(pitch_buf_[i]) - mean;
                energy += v * v;
            }
            if (energy > 1.0e6f) {
                /* NSDF（McLeod）：2Σx[i]x[i+τ] / Σ(x[i]²+x[i+τ]²)。
                 * 白噪声≈0（不会被最短 lag 骗成高音），周期信号峰值≈1。 */
                float norms[128] = {};
                const int n = max_lag - min_lag + 1;
                if (n > 0 && n <= static_cast<int>(sizeof(norms) / sizeof(norms[0]))) {
                    for (int k = 0; k < n; ++k) {
                        const int lag = min_lag + k;
                        float num = 0.0f;
                        float den = 0.0f;
                        for (int i = 0; i < kN - lag; ++i) {
                            const float a = static_cast<float>(pitch_buf_[i]) - mean;
                            const float b = static_cast<float>(pitch_buf_[i + lag]) - mean;
                            num += a * b;
                            den += a * a + b * b;
                        }
                        norms[k] = (den > 0.0f) ? (2.0f * num / den) : 0.0f;
                    }
                    float best = 0.0f;
                    for (int k = 0; k < n; ++k) {
                        if (norms[k] > best) {
                            best = norms[k];
                        }
                    }
                    const float conf =
                        static_cast<float>(DEEP_DOG_POV_SOUND_PITCH_MIN_CONF) / 100.0f;
                    if (best >= conf) {
                        /* 只接受区间内部的局部极大：低频底噪（空调/电源哼声）在 lag17..106
                         * 内是一条单调下降的旁瓣，没有内部极大 → 直接判为无效，
                         * 否则会被当成 941Hz（min_lag）。 */
                        int pick = -1;
                        for (int k = 1; k + 1 < n; ++k) {
                            if (norms[k] >= 0.9f * best && norms[k] >= norms[k - 1] &&
                                norms[k] >= norms[k + 1]) {
                                pick = k;
                                break;
                            }
                        }
                        if (pick >= 0) {
                            /* 抛物线插值细化 lag，消除 1 个采样的量化误差 */
                            float refined = static_cast<float>(min_lag + pick);
                            if (pick > 0 && pick + 1 < n) {
                                const float y0 = norms[pick - 1];
                                const float y1 = norms[pick];
                                const float y2 = norms[pick + 1];
                                const float d = y0 - 2.0f * y1 + y2;
                                if (fabsf(d) > 1.0e-6f) {
                                    refined += 0.5f * (y0 - y2) / d;
                                }
                            }
                            if (refined > 1.0f) {
                                detected_hz = static_cast<int>(16000.0f / refined + 0.5f);
                            }
                        }
                    }
                }
            }
        }
        /* 稳定性：连续 N 帧相对变化 ≤ PCT% 才认（口风琴稳定，噪声 lag 会乱跳） */
        if (detected_hz > 0) {
            const int tol = std::max(1, pitch_last_hz_ * DEEP_DOG_POV_SOUND_PITCH_STABLE_PCT / 100);
            const int diff = detected_hz - pitch_last_hz_;
            const bool stable = pitch_last_hz_ > 0 && (diff < 0 ? -diff : diff) <= tol;
            pitch_conf_hits_ = stable ? (pitch_conf_hits_ + 1) : 1;
            pitch_last_hz_ = detected_hz;
            if (pitch_conf_hits_ >= DEEP_DOG_POV_SOUND_PITCH_STABLE_FRAMES) {
                sound_pitch_hz_ = detected_hz;
                pitch_last_us_ = now_us;
            }
        } else {
            pitch_conf_hits_ = 0;
            pitch_last_hz_ = 0;
        }
        /* 静音超时：超过 SILENCE_MS 没有稳定音高 → 归零熄灭 */
        if (pitch_last_us_ == 0 ||
            now_us - pitch_last_us_ >
                static_cast<int64_t>(DEEP_DOG_POV_SOUND_PITCH_SILENCE_MS) * 1000) {
            sound_pitch_hz_ = 0;
        }
        if (sound_pitch_hz_ > 0) {
            const float lo = logf(static_cast<float>(DEEP_DOG_POV_SOUND_PITCH_MIN_HZ));
            const float hi = logf(static_cast<float>(DEEP_DOG_POV_SOUND_PITCH_MAX_HZ));
            float norm = (logf(static_cast<float>(sound_pitch_hz_)) - lo) / (hi - lo);
            norm = std::max(0.0f, std::min(1.0f, norm));
            target = norm * static_cast<float>(rows_);
        }
    }
    if (target > static_cast<float>(rows_)) {
        target = static_cast<float>(rows_);
    }
    const float k = (target > sound_lit_) ? static_cast<float>(DEEP_DOG_POV_SOUND_ATTACK) / 100.0f
                                          : static_cast<float>(DEEP_DOG_POV_SOUND_DECAY) / 100.0f;
    sound_lit_ += (target - sound_lit_) * k;
    if (sound_lit_ < 0.05f) {
        sound_lit_ = 0.0f;
    }
}

bool PovEngine::SetShow(int effect) {
    std::lock_guard<std::mutex> lk(mutex_);
    if (effect < 0) {
        show_effect_ = -1;
    } else {
        show_effect_ = std::min(effect, DEEP_DOG_POV_SHOW_EFFECT_COUNT - 1);
    }
    show_start_ms_ = NowMs();
    ESP_LOGI(TAG, "pov show effect=%d", show_effect_);
    return true;
}

std::string PovEngine::NextModeJson() {
    std::lock_guard<std::mutex> lk(mutex_);
    int next = static_cast<int>(mode_) + 1;
    if (next > static_cast<int>(PovMode::kShow)) {
        next = 0;
    }
    SetModeLocked(static_cast<PovMode>(next));
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON_AddStringToObject(root, "mode", ModeNameOf(mode_));
    cJSON_AddNumberToObject(root, "index", static_cast<int>(mode_));
    return DumpJson(root);
}

std::string PovEngine::PrevModeJson() {
    std::lock_guard<std::mutex> lk(mutex_);
    int prev = static_cast<int>(mode_) - 1;
    if (prev < 0) {
        prev = static_cast<int>(PovMode::kShow);
    }
    SetModeLocked(static_cast<PovMode>(prev));
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON_AddStringToObject(root, "mode", ModeNameOf(mode_));
    cJSON_AddNumberToObject(root, "index", static_cast<int>(mode_));
    return DumpJson(root);
}

std::string PovEngine::StatusJson() const {
    std::lock_guard<std::mutex> lk(mutex_);
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    cJSON_AddStringToObject(root, "mode", ModeNameOf(mode_));
    cJSON_AddNumberToObject(root, "mode_index", static_cast<int>(mode_));
    cJSON_AddStringToObject(root, "color_mode",
                            color_mode_ == PovColorMode::kRainbow ? "rainbow" : "solid");
    cJSON_AddNumberToObject(root, "r", color_.r);
    cJSON_AddNumberToObject(root, "g", color_.g);
    cJSON_AddNumberToObject(root, "b", color_.b);
    cJSON_AddNumberToObject(root, "level", level_);
    cJSON_AddNumberToObject(root, "brightness_cap", brightness_cap_);
    cJSON_AddNumberToObject(root, "brightness",
                            level_ * brightness_cap_ / DEEP_DOG_POV_MAX_BRIGHTNESS_LEVEL);
    cJSON_AddNumberToObject(root, "columns", cols_);
    cJSON_AddNumberToObject(root, "interval_ms", interval_ms_);
    cJSON_AddNumberToObject(root, "row_offset", row_offset_);
    cJSON_AddBoolToObject(root, "flip_rows", flip_rows_);
    cJSON_AddBoolToObject(root, "flip_cols", flip_cols_);
    cJSON_AddNumberToObject(root, "band_len", band_len_);
    cJSON_AddNumberToObject(root, "rows", rows_);
    cJSON_AddNumberToObject(root, "surfaces", strip2_ ? 2 : 1);
    cJSON_AddBoolToObject(root, "ok", strip_ != nullptr);
    cJSON_AddNumberToObject(root, "gyro_x", static_cast<int>(last_gyro_[0]));
    cJSON_AddNumberToObject(root, "gyro_y", static_cast<int>(last_gyro_[1]));
    cJSON_AddNumberToObject(root, "gyro_z", static_cast<int>(last_gyro_[2]));
    cJSON_AddNumberToObject(root, "swing_axis", swing_axis_);
    cJSON_AddBoolToObject(root, "swing_invert", swing_invert_);
    cJSON_AddBoolToObject(root, "swing_enable", swing_enable_);
    cJSON_AddBoolToObject(root, "swing_reverse", swing_reverse_);
    cJSON_AddBoolToObject(root, "trigger_enable", trigger_enable_);
    cJSON_AddBoolToObject(root, "trigger_active", scanning_);
    cJSON_AddNumberToObject(root, "trigger_dir", trigger_dir_);
    cJSON_AddNumberToObject(root, "trigger_g", trigger_g_);
    cJSON_AddNumberToObject(root, "trigger_interval_ms",
                            static_cast<int>((trigger_interval_us_ > 0 ? trigger_interval_us_
                                                                       : static_cast<int64_t>(interval_ms_) * 1000) /
                                             1000));
    cJSON_AddNumberToObject(root, "half_period_ms", static_cast<int>(half_period_us_ / 1000));
    {
        int64_t prof[DEEP_DOG_POV_MAX_COLS] = {};
        int cnt = 0;
        const int64_t base_us = (trigger_interval_us_ > 0)
                                    ? trigger_interval_us_
                                    : static_cast<int64_t>(interval_ms_) * 1000;
        ComputeScanProfile(cols_, base_us, trigger_profile_, prof, &cnt);
        int64_t total_us = 0;
        for (int k = 0; k < cnt; ++k) {
            total_us += prof[k];
        }
        auto ms_of = [&prof](int idx, int count) -> int {
            if (count <= 0) {
                return 0;
            }
            const int k = std::max(0, std::min(count - 1, idx));
            return static_cast<int>((prof[k] + 500) / 1000);
        };
        cJSON_AddNumberToObject(root, "trigger_profile", trigger_profile_);
        cJSON_AddNumberToObject(root, "scan_iv_ms_edge", ms_of(0, cnt));
        cJSON_AddNumberToObject(root, "scan_iv_ms_mid", ms_of(cnt / 2, cnt));
        cJSON_AddNumberToObject(root, "scan_iv_ms_last", ms_of(cnt - 1, cnt));
        cJSON_AddNumberToObject(root, "scan_total_ms", static_cast<int>(total_us / 1000));
    }
    cJSON_AddNumberToObject(root, "sound_source", sound_source_);
    cJSON_AddNumberToObject(root, "sound_level", sound_level_);
    cJSON_AddNumberToObject(root, "sound_pitch_hz", sound_pitch_hz_);
    cJSON_AddNumberToObject(root, "sound_lit", static_cast<int>(sound_lit_ + 0.5f));
    cJSON_AddNumberToObject(root, "sound_gain", sound_gain_);
    {
        const uint32_t now_ms = NowMs();
        const uint32_t show_base =
            (show_start_ms_ != 0 && now_ms >= show_start_ms_) ? (now_ms - show_start_ms_) : now_ms;
        const int eff =
            (show_effect_ >= 0)
                ? show_effect_
                : static_cast<int>((show_base / DEEP_DOG_POV_SHOW_SEG_MS) %
                                   static_cast<uint32_t>(DEEP_DOG_POV_SHOW_EFFECT_COUNT));
        cJSON_AddNumberToObject(root, "show_effect", eff);
        cJSON_AddStringToObject(root, "show_effect_name", ShowEffectName(eff));
    }
    AddGameToJson(root, game_);
    return DumpJson(root);
}

std::string PovEngine::GameStatusJson() const {
    std::lock_guard<std::mutex> lk(mutex_);
    cJSON* root = cJSON_CreateObject();
    if (!root) {
        return "{}";
    }
    AddGameToJson(root, game_);
    return DumpJson(root);
}

#endif  // DEEP_DOG_POV_ENABLE
