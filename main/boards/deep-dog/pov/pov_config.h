#pragma once

#include <cstdint>

/**
 * 摇摇棒（POV）模块参数。
 * 硬件 GPIO / 灯珠数在 board `config.h`（DEEP_DOG_POV_STRIPx_*），本文件只放渲染/交互参数。
 * 需求出处：docs/requirements/pov/POV-01 / POV-02 / POV-03。
 */

/** 模式顺序：教学（1–8）→ 互动/氛围（9–11）→ 娱乐（12–15）；触摸键 1 短按按此循环。 */
enum class PovMode : uint8_t {
    kOff = 0,
    kDot = 1,
    kSurface = 2,
    kText = 3,
    kClock = 4,
    kWords = 5,     /* 猜单词 */
    kSpeak = 6,     /* 英文跟读分页显示 */
    kFace = 7,
    kImage = 8,
    kSound = 9,     /* 识音亮灯 */
    kFlow = 10,     /* 双向流星 */
    kSparkle = 11,  /* 星光闪烁 */
    kBreathe = 12,
    kMarquee = 13,
    kSolid = 14,
    kGame = 15,
    kShow = 16,     /* 动感秀：6 种氛围效果轮换 */
};

enum class PovColorMode : uint8_t {
    kSolid = 0,
    kRainbow = 1,
};

struct PovRgb {
    uint8_t r = 0, g = 0, b = 0;
};

/** 画布上限；帧缓冲固定 stride=64，rows/cols 均 <= 64 */
#define DEEP_DOG_POV_MAX_ROWS 64
#define DEEP_DOG_POV_MAX_COLS 64
#define DEEP_DOG_POV_FRAME_STRIDE 64

#ifndef DEEP_DOG_POV_ROWS
#define DEEP_DOG_POV_ROWS 64
#endif

/* ---- 扫描 ---- */
#ifndef DEEP_DOG_POV_COLUMNS
#define DEEP_DOG_POV_COLUMNS 64
#endif
#ifndef DEEP_DOG_POV_MIN_COLUMNS
#define DEEP_DOG_POV_MIN_COLUMNS 8
#endif
#ifndef DEEP_DOG_POV_COLUMN_INTERVAL_MS
#define DEEP_DOG_POV_COLUMN_INTERVAL_MS 4
#endif
#ifndef DEEP_DOG_POV_MIN_COLUMN_INTERVAL_MS
#define DEEP_DOG_POV_MIN_COLUMN_INTERVAL_MS 2
#endif
#ifndef DEEP_DOG_POV_MAX_COLUMN_INTERVAL_MS
#define DEEP_DOG_POV_MAX_COLUMN_INTERVAL_MS 20
#endif
/** 双面（STRIP1_ENABLE=1）时每列要输出两条，列间隔下限自动抬到该值 */
#ifndef DEEP_DOG_POV_DUAL_MIN_INTERVAL_MS
#define DEEP_DOG_POV_DUAL_MIN_INTERVAL_MS 6
#endif

/* ---- 亮度 / 颜色 ---- */
/** 开机默认模式（POV-09）：solid = 静态彩虹温柔渐变；dot 静止时会“一闪一闪” */
#ifndef DEEP_DOG_POV_DEFAULT_MODE_NAME
#define DEEP_DOG_POV_DEFAULT_MODE_NAME "solid"
#endif
/** 默认取色模式：1=七彩流光（POV-09 默认），0=单色 */
#ifndef DEEP_DOG_POV_DEFAULT_COLOR_MODE_RAINBOW
#define DEEP_DOG_POV_DEFAULT_COLOR_MODE_RAINBOW 1
#endif
#ifndef DEEP_DOG_POV_BRIGHTNESS_CAP
#define DEEP_DOG_POV_BRIGHTNESS_CAP 96  /* 0..255，限制全亮电流（Mac USB 供电） */
#endif
#ifndef DEEP_DOG_POV_DEFAULT_BRIGHTNESS_LEVEL
#define DEEP_DOG_POV_DEFAULT_BRIGHTNESS_LEVEL 2
#endif
#ifndef DEEP_DOG_POV_MAX_BRIGHTNESS_LEVEL
#define DEEP_DOG_POV_MAX_BRIGHTNESS_LEVEL 8
#endif
#ifndef DEEP_DOG_POV_DEFAULT_COLOR_R
#define DEEP_DOG_POV_DEFAULT_COLOR_R 0
#endif
#ifndef DEEP_DOG_POV_DEFAULT_COLOR_G
#define DEEP_DOG_POV_DEFAULT_COLOR_G 180
#endif
#ifndef DEEP_DOG_POV_DEFAULT_COLOR_B
#define DEEP_DOG_POV_DEFAULT_COLOR_B 255
#endif

/* ---- 彩虹（静态模式缓慢渐变）---- */
/** 静态模式（solid/breathe/marquee）彩虹色相旋转一圈的时间 */
#ifndef DEEP_DOG_POV_RAINBOW_PERIOD_MS
#define DEEP_DOG_POV_RAINBOW_PERIOD_MS 12000
#endif
/** 沿灯带方向（行）的固定色相差，越大颜色层次越多 */
#ifndef DEEP_DOG_POV_RAINBOW_SPREAD_DEG
#define DEEP_DOG_POV_RAINBOW_SPREAD_DEG 120
#endif
/** 亮度缓慢起伏周期与幅度（百分比） */
#ifndef DEEP_DOG_POV_RAINBOW_PULSE_PERIOD_MS
#define DEEP_DOG_POV_RAINBOW_PULSE_PERIOD_MS 5000
#endif
#ifndef DEEP_DOG_POV_RAINBOW_PULSE_DEPTH
#define DEEP_DOG_POV_RAINBOW_PULSE_DEPTH 25
#endif

/* ---- 布局 ---- */
/** 文字/时钟默认贴远端（row0=棒尖）：挥动半径最大，观感更好。0..48 */
#ifndef DEEP_DOG_POV_TEXT_ROW_OFFSET
#define DEEP_DOG_POV_TEXT_ROW_OFFSET 0
#endif
/** 表情绘制边长（像素）：32×32 贴远端，减小挥动幅度 */
#ifndef DEEP_DOG_POV_FACE_SIZE
#define DEEP_DOG_POV_FACE_SIZE 32
#endif
#ifndef DEEP_DOG_POV_DEFAULT_BAND_LEN
/* POV-09：线成面默认 32 灯（原 8），一次挥动更厚的一片 */
#define DEEP_DOG_POV_DEFAULT_BAND_LEN 32
#endif
/** 默认垂直方向：1 = 图像 row0 映射到远端（LED63），点/面与文字都在远端且正向 */
#ifndef DEEP_DOG_POV_DEFAULT_FLIP_ROWS
#define DEEP_DOG_POV_DEFAULT_FLIP_ROWS 1
#endif
#ifndef DEEP_DOG_POV_TEXT_MAX_CHARS
#define DEEP_DOG_POV_TEXT_MAX_CHARS 8
#endif

/* ---- IMU 摆动方向（避免回程镜像）---- */
#ifndef DEEP_DOG_POV_SWING_ENABLE_DEFAULT
#define DEEP_DOG_POV_SWING_ENABLE_DEFAULT 1
#endif
/** 0=自动（取三轴中 |g| 最大者） 1=x 2=y 3=z */
#ifndef DEEP_DOG_POV_SWING_AXIS_DEFAULT
#define DEEP_DOG_POV_SWING_AXIS_DEFAULT 0
#endif
/** 角速度阈值（dps）：低于该值保持上次方向，避免静止时抖动 */
#ifndef DEEP_DOG_POV_SWING_THRESHOLD_DPS
#define DEEP_DOG_POV_SWING_THRESHOLD_DPS 25
#endif
/** 每 N 列采样一次 IMU（4ms×4 ≈ 16ms） */
#ifndef DEEP_DOG_POV_SWING_SAMPLE_EVERY_COLS
#define DEEP_DOG_POV_SWING_SAMPLE_EVERY_COLS 4
#endif

/* ---- 挥动触发同步（换向才开始画一帧）---- */
#ifndef DEEP_DOG_POV_TRIGGER_ENABLE_DEFAULT
#define DEEP_DOG_POV_TRIGGER_ENABLE_DEFAULT 1
#endif
/** 触发所需的最小角速度（dps）：低于该值视为没在挥动 */
#ifndef DEEP_DOG_POV_TRIGGER_MIN_DPS
#define DEEP_DOG_POV_TRIGGER_MIN_DPS 35
#endif
/** 两次触发的最小间隔（ms），防抖 */
#ifndef DEEP_DOG_POV_TRIGGER_DEBOUNCE_MS
#define DEEP_DOG_POV_TRIGGER_DEBOUNCE_MS 80
#endif
/** 一帧占用半周期的百分比（留出换向减速段） */
#ifndef DEEP_DOG_POV_TRIGGER_SPAN_PERCENT
#define DEEP_DOG_POV_TRIGGER_SPAN_PERCENT 85
#endif
/** 列时序模板：0=均匀（每列等时） 1=正弦/acos（中间快、两端慢，角度近似均匀） */
#ifndef DEEP_DOG_POV_TRIGGER_PROFILE_DEFAULT
#define DEEP_DOG_POV_TRIGGER_PROFILE_DEFAULT 1
#endif
/** 正弦时序下每列时长的上下限（us） */
#ifndef DEEP_DOG_POV_TRIGGER_MIN_INTERVAL_US
#define DEEP_DOG_POV_TRIGGER_MIN_INTERVAL_US 1500
#endif
#ifndef DEEP_DOG_POV_TRIGGER_MAX_INTERVAL_US
#define DEEP_DOG_POV_TRIGGER_MAX_INTERVAL_US 30000
#endif
/** 正弦时序权重夹紧（相对平均列间隔的百分比）：只做轻微差异，防端列被拉宽/中间被压短 */
#ifndef DEEP_DOG_POV_TRIGGER_WEIGHT_MIN_PCT
#define DEEP_DOG_POV_TRIGGER_WEIGHT_MIN_PCT 80
#endif
#ifndef DEEP_DOG_POV_TRIGGER_WEIGHT_MAX_PCT
#define DEEP_DOG_POV_TRIGGER_WEIGHT_MAX_PCT 125
#endif

/* ---- 内容节奏 ---- */
#ifndef DEEP_DOG_POV_CHAR_HOLD_MS
#define DEEP_DOG_POV_CHAR_HOLD_MS 800
#endif
#ifndef DEEP_DOG_POV_FACE_HOLD_MS
#define DEEP_DOG_POV_FACE_HOLD_MS 2000
#endif
#ifndef DEEP_DOG_POV_BREATHE_PERIOD_MS
#define DEEP_DOG_POV_BREATHE_PERIOD_MS 2000
#endif
#ifndef DEEP_DOG_POV_MARQUEE_STEP_MS
#define DEEP_DOG_POV_MARQUEE_STEP_MS 80
#endif
#ifndef DEEP_DOG_POV_CLOCK_UTC_OFFSET_SEC
#define DEEP_DOG_POV_CLOCK_UTC_OFFSET_SEC (8 * 3600)  /* UTC+8 */
#endif
#ifndef DEEP_DOG_POV_WIN_ANIM_MS
#define DEEP_DOG_POV_WIN_ANIM_MS 3000
#endif
#ifndef DEEP_DOG_POV_LOSE_ANIM_MS
#define DEEP_DOG_POV_LOSE_ANIM_MS 2000
#endif

/* ---- 消消乐 ---- */
#ifndef DEEP_DOG_POV_GAME_DEFAULT_TOTAL
#define DEEP_DOG_POV_GAME_DEFAULT_TOTAL 25
#endif
#ifndef DEEP_DOG_POV_GAME_DEFAULT_SPEED
#define DEEP_DOG_POV_GAME_DEFAULT_SPEED 2
#endif
#ifndef DEEP_DOG_POV_GAME_COLOR_COUNT
/* 消消乐颜色数：取 kPovColors 前 N 个（红/绿/蓝，低龄易分辨） */
#define DEEP_DOG_POV_GAME_COLOR_COUNT 3
#endif
/** 游戏速度表（每格耗时 ms，L1..L5）：默认 L2，比旧版慢 5 倍 */
#ifndef DEEP_DOG_POV_GAME_SPEED_1_MS
#define DEEP_DOG_POV_GAME_SPEED_1_MS 6000
#endif
#ifndef DEEP_DOG_POV_GAME_SPEED_2_MS
#define DEEP_DOG_POV_GAME_SPEED_2_MS 2250
#endif
#ifndef DEEP_DOG_POV_GAME_SPEED_3_MS
#define DEEP_DOG_POV_GAME_SPEED_3_MS 1200
#endif
#ifndef DEEP_DOG_POV_GAME_SPEED_4_MS
#define DEEP_DOG_POV_GAME_SPEED_4_MS 800
#endif
#ifndef DEEP_DOG_POV_GAME_SPEED_5_MS
#define DEEP_DOG_POV_GAME_SPEED_5_MS 600
#endif

/* ---- 猜单词 / 英文跟读（POV-06）---- */
#ifndef DEEP_DOG_POV_WORD_FLASH_OK_MS
#define DEEP_DOG_POV_WORD_FLASH_OK_MS 1200
#endif
#ifndef DEEP_DOG_POV_WORD_FLASH_ERR_MS
#define DEEP_DOG_POV_WORD_FLASH_ERR_MS 400
#endif
#ifndef DEEP_DOG_POV_WORD_FLASH_REVEAL_MS
#define DEEP_DOG_POV_WORD_FLASH_REVEAL_MS 2000
#endif
#ifndef DEEP_DOG_POV_SPEAK_PAGE_MS
#define DEEP_DOG_POV_SPEAK_PAGE_MS 1200
#endif
#ifndef DEEP_DOG_POV_JUDGE_MS
#define DEEP_DOG_POV_JUDGE_MS 1500
#endif

/* ---- 识音亮灯（POV-07 / POV-09）---- */
/** 默认映射：0=音量 1=音高（POV-09 默认音量） */
#ifndef DEEP_DOG_POV_SOUND_SOURCE_DEFAULT
#define DEEP_DOG_POV_SOUND_SOURCE_DEFAULT 0
#endif
/** 电平超过该时长没有更新即视为无声（us 级毫秒，防 TTS/无麦时冻结） */
#ifndef DEEP_DOG_POV_SOUND_STALE_MS
#define DEEP_DOG_POV_SOUND_STALE_MS 600
#endif
#ifndef DEEP_DOG_POV_SOUND_PITCH_MIN_HZ
#define DEEP_DOG_POV_SOUND_PITCH_MIN_HZ 150
#endif
#ifndef DEEP_DOG_POV_SOUND_PITCH_MAX_HZ
#define DEEP_DOG_POV_SOUND_PITCH_MAX_HZ 900
#endif
/** 归一化自相关峰值阈值（×100）：低于此值不认（噪声底） */
#ifndef DEEP_DOG_POV_SOUND_PITCH_MIN_CONF
#define DEEP_DOG_POV_SOUND_PITCH_MIN_CONF 55
#endif
/** 连续 N 帧音高相对变化 ≤ PCT% 才认（抑制噪声抖动） */
#ifndef DEEP_DOG_POV_SOUND_PITCH_STABLE_FRAMES
#define DEEP_DOG_POV_SOUND_PITCH_STABLE_FRAMES 3
#endif
#ifndef DEEP_DOG_POV_SOUND_PITCH_STABLE_PCT
#define DEEP_DOG_POV_SOUND_PITCH_STABLE_PCT 6
#endif
/** 超过该时长没有稳定音高 → 视为静音，强制熄灭 */
#ifndef DEEP_DOG_POV_SOUND_PITCH_SILENCE_MS
#define DEEP_DOG_POV_SOUND_PITCH_SILENCE_MS 250
#endif
/** 灯数平滑系数（×100）：上升快、回落慢 */
#ifndef DEEP_DOG_POV_SOUND_ATTACK
#define DEEP_DOG_POV_SOUND_ATTACK 50
#endif
#ifndef DEEP_DOG_POV_SOUND_DECAY
#define DEEP_DOG_POV_SOUND_DECAY 12
#endif
/** 七彩流动速度（度/秒）：识音模式 rainbow 色相随时间旋转；0=静止不流动 */
#ifndef DEEP_DOG_POV_SOUND_RAINBOW_FLOW_DEG_PER_SEC
#define DEEP_DOG_POV_SOUND_RAINBOW_FLOW_DEG_PER_SEC 90
#endif

/* ---- 氛围灯效（POV-07）---- */
/** 动感秀（POV-09）：每段时长与效果数 */
#ifndef DEEP_DOG_POV_SHOW_SEG_MS
#define DEEP_DOG_POV_SHOW_SEG_MS 5000
#endif
#ifndef DEEP_DOG_POV_SHOW_EFFECT_COUNT
#define DEEP_DOG_POV_SHOW_EFFECT_COUNT 12
#endif
#ifndef DEEP_DOG_POV_FLOW_PERIOD_MS
#define DEEP_DOG_POV_FLOW_PERIOD_MS 2200
#endif
#ifndef DEEP_DOG_POV_FLOW_TRAIL
#define DEEP_DOG_POV_FLOW_TRAIL 10
#endif
#ifndef DEEP_DOG_POV_SPARKLE_COUNT
#define DEEP_DOG_POV_SPARKLE_COUNT 16
#endif

/* ---- 任务 ---- */
#ifndef DEEP_DOG_POV_TASK_STACK
#define DEEP_DOG_POV_TASK_STACK 5120
#endif
#ifndef DEEP_DOG_POV_TASK_PRIO
/* 必须低于 audio_afe(3)：否则忙等会饿死唤醒词检测 */
#define DEEP_DOG_POV_TASK_PRIO 2
#endif
#ifndef DEEP_DOG_POV_TASK_CORE
#define DEEP_DOG_POV_TASK_CORE 1
#endif

/* ---- 调试 ---- */
#ifndef DEEP_DOG_POV_DEBUG_DUMP
#define DEEP_DOG_POV_DEBUG_DUMP 0
#endif
