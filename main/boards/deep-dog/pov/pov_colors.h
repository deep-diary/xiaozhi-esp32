#pragma once

#include <cmath>
#include <cstring>
#include <strings.h>

#include "pov/pov_config.h"

/** 说得出名字的颜色表；前 6 个（红绿蓝青黄紫）同时用于消消乐，便于识别。 */
struct PovNamedColor {
    const char* zh;
    const char* en;
    PovRgb rgb;
};

inline constexpr PovNamedColor kPovColors[] = {
    {"红", "red", {255, 0, 0}},      {"绿", "green", {0, 255, 0}},
    {"蓝", "blue", {0, 80, 255}},    {"青", "cyan", {0, 220, 255}},
    {"黄", "yellow", {255, 200, 0}}, {"紫", "purple", {160, 0, 255}},
    {"橙", "orange", {255, 110, 0}}, {"粉", "pink", {255, 80, 160}},
    {"白", "white", {255, 255, 255}},
};

inline constexpr int kPovColorCount = static_cast<int>(sizeof(kPovColors) / sizeof(kPovColors[0]));

inline bool PovIsRainbowName(const char* name) {
    if (!name) {
        return false;
    }
    return strcasecmp(name, "rainbow") == 0 || strcmp(name, "彩虹") == 0 || strcmp(name, "彩色") == 0;
}

/** 返回 kPovColors 下标；未知名返回 -1。 */
inline int PovColorIndexFromName(const char* name) {
    if (!name) {
        return -1;
    }
    for (int i = 0; i < kPovColorCount; ++i) {
        if (strcasecmp(name, kPovColors[i].en) == 0 || strcmp(name, kPovColors[i].zh) == 0) {
            return i;
        }
    }
    /* 常见别名 */
    if (strcmp(name, "红色") == 0) return 0;
    if (strcmp(name, "绿色") == 0) return 1;
    if (strcmp(name, "蓝色") == 0) return 2;
    if (strcmp(name, "青色") == 0) return 3;
    if (strcmp(name, "黄色") == 0) return 4;
    if (strcmp(name, "紫色") == 0) return 5;
    if (strcmp(name, "橙色") == 0) return 6;
    if (strcmp(name, "粉色") == 0) return 7;
    if (strcmp(name, "白色") == 0) return 8;
    return -1;
}

inline PovRgb PovHsvToRgb(float h, float s, float v) {
    h = fmodf(h, 360.0f);
    if (h < 0) {
        h += 360.0f;
    }
    const float c = v * s;
    const float x = c * (1.0f - fabsf(fmodf(h / 60.0f, 2.0f) - 1.0f));
    const float m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60) {
        r = c; g = x;
    } else if (h < 120) {
        r = x; g = c;
    } else if (h < 180) {
        g = c; b = x;
    } else if (h < 240) {
        g = x; b = c;
    } else if (h < 300) {
        r = x; b = c;
    } else {
        r = c; b = x;
    }
    return {static_cast<uint8_t>((r + m) * 255.0f + 0.5f),
            static_cast<uint8_t>((g + m) * 255.0f + 0.5f),
            static_cast<uint8_t>((b + m) * 255.0f + 0.5f)};
}
