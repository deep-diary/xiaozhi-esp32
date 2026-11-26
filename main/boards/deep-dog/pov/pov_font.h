#pragma once

#include <cstdint>

/**
 * 8×16 单元格点阵字库：核心 5×7，纵向放大 2 倍（5×14 墨迹，居中于 8×16）。
 * 需求：docs/requirements/pov/POV-04-font-icon-bitmap.md
 */
namespace pov_font {

constexpr int kCellW = 8;
constexpr int kCellH = 16;

/** 把 text 渲染到索引帧（1=亮），居中；返回实际渲染字符数。 */
int RenderText(const char* text, uint8_t* frame, int rows, int cols, int row_offset, uint8_t ink_index);

/** 调试：把单字符点阵转成 16 行 ASCII（每行 8 字符）。 */
void DumpGlyph(char c, char out[16][9]);

}  // namespace pov_font
