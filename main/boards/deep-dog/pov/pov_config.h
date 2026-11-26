#pragma once

#include <cstdint>

/**
 * 摇摇棒（POV）模块参数。
 * 硬件 GPIO / 灯珠数在 board `config.h`（DEEP_DOG_POV_STRIPx_*），本文件只放渲染/交互参数。
 * 需求出处：docs/requirements/pov/POV-01 / POV-02 / POV-03。
 */

enum class PovMode : uint8_t {
    kOff = 0,
    kDot = 1,
    kSurface = 2,
    kText = 3,
    kClock = 4,
    kFace = 5,
    kImage = 6,
    kBreathe = 7,
    kMarquee = 8,
    kSolid = 9,
    kGame = 10,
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
#define DEEP_DOG_POV_DEFAULT_BAND_LEN 8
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
/* 消消乐颜色数：取 kPovColors 前 N 个（默认红/绿/蓝/青/黄/紫，高对比易识别） */
#define DEEP_DOG_POV_GAME_COLOR_COUNT 6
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
