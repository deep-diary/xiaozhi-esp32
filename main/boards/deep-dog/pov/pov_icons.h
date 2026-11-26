#pragma once

#include <cstdint>

#include "pov/pov_config.h"

/** 64×64 程序化彩色图标 / 表情 / 胜利烟花。需求：POV-04。 */
namespace pov_icons {

struct Palette {
    PovRgb c[8];
    int n = 0;
};

enum class Face : uint8_t {
    kSmile = 0,
    kWink = 1,
    kWow = 2,
    kSad = 3,
    kCount = 4,
};

/** 渲染内置图标；未知名称返回 false。 */
bool Render(const char* name, uint8_t* frame, int rows, int cols, Palette* pal);

/** 名称是否为已知图标（中英文别名）。 */
bool Known(const char* name);

void RenderFace(Face face, uint8_t* frame, int rows, int cols, Palette* pal);

/** 把表情渲染到 [x0, x0+w) × [y0, y0+h) 区域（越界自动裁剪）。 */
void RenderFaceAt(Face face, uint8_t* frame, int rows, int cols, int x0, int y0, int w, int h,
                  Palette* pal);

void RenderFireworks(int phase, uint8_t* frame, int rows, int cols, Palette* pal);

}  // namespace pov_icons
