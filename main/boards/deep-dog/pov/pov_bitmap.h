#pragma once

#include <cstddef>
#include <cstdint>

/** 64×64 单色位图解码（hex，1024 字符）。需求：POV-04。 */
namespace pov_bitmap {

enum class Result {
    kOk = 0,
    kLen,   /* E_BITMAP_LEN */
    kChar,  /* E_BITMAP_CHAR */
};

const char* ErrorCode(Result r);

/**
 * 解码 hex 到索引帧：1=亮、0=灭。
 * 行优先，每行 16 hex（64 bit），MSB 为最左列；允许空白字符。
 */
Result DecodeHex(const char* hex, size_t len, uint8_t* frame, int rows, int cols);

}  // namespace pov_bitmap
