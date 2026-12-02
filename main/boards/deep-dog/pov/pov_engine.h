#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include "led/circular_strip.h"
#include "pov/pov_config.h"
#include "pov/pov_game.h"
#include "pov/pov_icons.h"
#include "pov/pov_word_game.h"

class DeepDogImuSwitch;
class AudioService;

/**
 * POV 引擎：精确列扫描任务 + 模式状态机 + 亮度/颜色。
 * 需求：docs/requirements/pov/POV-02 / POV-03。
 */
class PovEngine {
public:
    PovEngine();
    ~PovEngine();

    bool Init(int gpio, int led_count);
    void Start();
    void Stop();
    bool ok() const { return strip_ != nullptr; }

    void SetAnnounceCallback(std::function<void(const std::string&)> cb) { announce_ = std::move(cb); }

    /* 模式 */
    bool SetMode(const std::string& name);
    void NextMode();
    void PrevMode();
    const char* ModeName() const;

    /* 样式 / 时序 / 布局 */
    bool SetColor(int r, int g, int b);
    bool SetColorByName(const std::string& name);
    void NextColor();
    bool SetBrightnessLevel(int level);
    /** 亮度上限（8..255，默认 DEEP_DOG_POV_BRIGHTNESS_CAP；不持久化） */
    bool SetBrightnessCap(int cap);
    void NextBrightness();
    bool SetTiming(int columns, int interval_ms);
    void CycleInterval();
    bool Configure(int row_offset, int flip_rows, int flip_cols, int band_len);
    void ToggleFlipRows();

    /** 绑定 BMI270 摆动开关（WiFi 后 IMU 初始化完成时调用） */
    void SetImuSwitch(DeepDogImuSwitch* sw);
    /** axis: -1不变 0自动 1=x 2=y 3=z；invert/enable: -1不变 0否 1是 */
    bool SetSwing(int axis, int invert, int enable);
    /** 挥动触发同步：enable -1不变/0关/1开；axis 同上；min_dps -1不变/10..200；
     *  profile -1不变/0均匀/1正弦（中间快两端慢） */
    bool SetTrigger(int enable, int axis, int min_dps, int profile = -1);

    /* 内容 */
    bool ShowText(const std::string& text);
    bool ShowIcon(const std::string& name);
    bool ShowBitmap(const std::string& hex);
    std::string LastError() const;

    /* 消消乐 */
    void GameStart(int total, int speed);
    void GameStop();
    void ToggleGame();
    std::string GameShoot(const std::string& color);
    bool GameSetSpeed(int level);

    /* 教学模式（POV-06） */
    std::string ShowWords(const std::string& text, int page_ms);
    bool ShowJudge(bool ok);
    std::string WordStart();
    std::string WordAnswer(bool correct);
    std::string WordNext();
    std::string WordStatusJson() const;
    bool WordStop();

    /* 识音亮灯（POV-07） */
    void SetAudioService(AudioService* svc);
    bool SetSound(int source, int gain);

    /* 动感秀（POV-09）：effect -1=自动轮换，0..5 固定 */
    bool SetShow(int effect);

    /* 模式：下一个 / 上一个（MCP next_mode / prev_mode） */
    std::string NextModeJson();
    std::string PrevModeJson();

    /* 状态 */
    std::string StatusJson() const;
    std::string GameStatusJson() const;

private:
    enum class ImageKind : uint8_t { kNone = 0, kIcon, kBitmap, kFireworks };

    static void TaskEntry(void* arg);
    void TaskLoop();
    void UpdateRefreshStats(int64_t us);

    void SetModeLocked(PovMode mode);
    void RebuildFrameLocked();
    void RenderColumnLocked(int col, StripColor* out);
    void UpdateContentLocked(uint32_t now_ms, std::string* announce);
    void StartWinLocked(uint32_t now_ms);
    void UpdateNowLocked();
    void SampleSwingLocked();
    /** 挥动触发：换向/起始挥动时返回 start_new=true */
    bool PollTriggerLocked(int64_t now_us, bool* start_new);
    /** 识音亮灯：更新音量/音高到点亮灯数（每 ≥20ms 调一次） */
    void UpdateSoundLocked(uint32_t now_ms);
    /** 跟读分页：按页切换并重建帧 */
    void AdvanceSpeakPageLocked(uint32_t now_ms);
    /** 猜单词：重建显示帧并把 word_ 同步到引擎 */
    void SyncWordDisplayLocked();
    /** 按当前 cols/interval/profile 重建逐列时长表（起帧前调用） */
    void BuildScanProfileLocked();

    static const char* ModeNameOf(PovMode mode);
    static bool ParseMode(const std::string& name, PovMode* out);
    /** 需要「换向触发」才好看的模式（点/线成面连续扫描即可，不触发） */
    static bool NeedsTrigger(PovMode mode);
    static uint32_t NowMs();

    CircularStrip* strip_ = nullptr;
    CircularStrip* strip2_ = nullptr;   /* 背面（同画面、可列镜像；STRIP1_ENABLE=1 时存在） */
    int rows_ = DEEP_DOG_POV_ROWS;
    TaskHandle_t task_ = nullptr;
    volatile bool running_ = false;

    mutable std::mutex mutex_;
    PovMode mode_ = PovMode::kSolid;
    PovColorMode color_mode_ = DEEP_DOG_POV_DEFAULT_COLOR_MODE_RAINBOW
                                   ? PovColorMode::kRainbow
                                   : PovColorMode::kSolid;
    PovRgb color_{DEEP_DOG_POV_DEFAULT_COLOR_R, DEEP_DOG_POV_DEFAULT_COLOR_G,
                  DEEP_DOG_POV_DEFAULT_COLOR_B};
    int color_index_ = -1;
    int level_ = DEEP_DOG_POV_DEFAULT_BRIGHTNESS_LEVEL;
    int brightness_cap_ = DEEP_DOG_POV_BRIGHTNESS_CAP;
    int cols_ = DEEP_DOG_POV_COLUMNS;
    int interval_ms_ = DEEP_DOG_POV_COLUMN_INTERVAL_MS;
    int row_offset_ = DEEP_DOG_POV_TEXT_ROW_OFFSET;
    bool flip_rows_ = DEEP_DOG_POV_DEFAULT_FLIP_ROWS != 0;
    bool flip_cols_ = false;
    int band_len_ = DEEP_DOG_POV_DEFAULT_BAND_LEN;

    /* IMU 摆动方向：避免回程左右镜像 */
    std::atomic<DeepDogImuSwitch*> imu_switch_{nullptr};
    bool swing_enable_ = DEEP_DOG_POV_SWING_ENABLE_DEFAULT != 0;
    int swing_axis_ = DEEP_DOG_POV_SWING_AXIS_DEFAULT;
    bool swing_invert_ = false;
    bool swing_reverse_ = false;
    bool pending_swing_reverse_ = false;
    float last_gyro_[3] = {0.0f, 0.0f, 0.0f};
    uint32_t last_swing_log_ms_ = 0;

    /* 挥动触发同步（换向才起帧） */
    bool trigger_enable_ = DEEP_DOG_POV_TRIGGER_ENABLE_DEFAULT != 0;
    int trigger_min_dps_ = DEEP_DOG_POV_TRIGGER_MIN_DPS;
    bool trigger_armed_ = false;
    int trigger_dir_ = 0;           /* -1/0/+1：当前挥动方向 */
    int trigger_g_ = 0;             /* 最近一次采样角速度（dps，已选轴） */
    bool scanning_ = false;         /* 正在输出一帧 */
    int scan_col_ = 0;
    bool strip_blanked_ = false;    /* 已写黑，避免重复发送 */
    int64_t scan_next_us_ = 0;
    int64_t last_reversal_us_ = 0;
    int64_t half_period_us_ = 0;
    int64_t trigger_interval_us_ = 0;  /* 0=未定，使用 interval_ms_ */
    int trigger_profile_ = DEEP_DOG_POV_TRIGGER_PROFILE_DEFAULT;  /* 0=均匀 1=正弦 */
    int64_t scan_iv_us_[DEEP_DOG_POV_MAX_COLS] = {};  /* 逐列时长（起帧时重建） */
    int scan_iv_count_ = 0;
    int64_t trigger_noimu_us_ = 0;     /* 最近一次 IMU 无数据的时刻（0=正常） */
    int64_t trigger_still_us_ = 0;     /* 静止起始时刻（用于重新武装） */

    uint8_t frame_[DEEP_DOG_POV_FRAME_STRIDE * DEEP_DOG_POV_MAX_ROWS] = {};
    pov_icons::Palette pal_{};

    /* 内容状态 */
    bool text_cycle_ = true;
    std::string text_;
    int seq_index_ = 0;
    int face_index_ = 0;
    ImageKind image_kind_ = ImageKind::kNone;
    std::string icon_name_;
    int firework_phase_ = -1;
    uint32_t last_content_ms_ = 0;
    int last_clock_sec_ = -1;
    int clock_colon_x_[2] = {-1, -1};   /* 时钟冒号所在列起点（-1=无） */
    uint32_t now_ms_ = 0;

    /* 胜利/失败庆祝 */
    bool win_anim_ = false;
    bool win_announced_ = false;
    bool lose_anim_ = false;
    bool lose_done_ = false;
    uint32_t win_start_ms_ = 0;

    PovGame game_;
    std::function<void(const std::string&)> announce_;

    /* 猜单词（POV-06） */
    PovWordGame word_game_;
    uint32_t word_flash_until_ms_ = 0;
    int word_flash_kind_ = 0;   /* 0无 1答对 2答错 3揭示 */

    /* 英文跟读 / 判分（POV-06） */
    std::vector<std::string> speak_pages_;
    int speak_page_index_ = 0;
    uint32_t speak_page_start_ms_ = 0;
    int speak_page_ms_ = DEEP_DOG_POV_SPEAK_PAGE_MS;
    PovMode judge_prev_mode_ = PovMode::kDot;
    uint32_t judge_until_ms_ = 0;

    /* 识音亮灯（POV-07） */
    std::atomic<AudioService*> audio_service_{nullptr};
    int sound_source_ = DEEP_DOG_POV_SOUND_SOURCE_DEFAULT;  /* 0=音量 1=音高 */
    int sound_gain_ = 100;      /* 50..300 */
    float sound_lit_ = 0.0f;    /* 平滑后的点亮灯数 */
    int sound_level_ = 0;       /* 0..100 */
    int sound_pitch_hz_ = 0;    /* 0=无声 */
    int64_t sound_last_us_ = 0;
    int pitch_conf_hits_ = 0;
    int pitch_last_hz_ = 0;      /* 上一帧检测到的音高（稳定性判据） */
    int64_t pitch_last_us_ = 0;  /* 最近一次“稳定音高”的时间 */
    int16_t pitch_buf_[1024] = {};

    /* 动感秀（POV-09）：-1=自动轮换，0..5 固定 */
    int show_effect_ = -1;
    uint32_t show_start_ms_ = 0;

    std::vector<StripColor> out_vec_;
    std::vector<StripColor> out2_vec_;

    /* 统计 */
    int64_t refresh_min_us_ = 0;
    int64_t refresh_max_us_ = 0;
    int64_t refresh_sum_us_ = 0;
    uint32_t refresh_count_ = 0;
    int behind_streak_ = 0;
    bool behind_logged_ = false;

    mutable std::string last_error_;
};
