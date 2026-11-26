#include "config.h"

#if DEEP_DOG_POV_ENABLE

#include "pov/pov_bitmap.h"

#include <cctype>
#include <cstring>

#include "pov/pov_config.h"

namespace pov_bitmap {

const char* ErrorCode(Result r) {
    switch (r) {
        case Result::kOk:
            return "OK";
        case Result::kLen:
            return "E_BITMAP_LEN";
        case Result::kChar:
            return "E_BITMAP_CHAR";
    }
    return "E_BITMAP";
}

namespace {

int HexVal(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

}  // namespace

Result DecodeHex(const char* hex, size_t len, uint8_t* frame, int rows, int cols) {
    if (!hex || !frame || rows <= 0 || cols <= 0 || cols % 4 != 0) {
        return Result::kLen;
    }
    const size_t expected = static_cast<size_t>(rows) * static_cast<size_t>(cols) / 4;
    size_t digits = 0;
    for (size_t i = 0; i < len; ++i) {
        const char c = hex[i];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            continue;
        }
        if (HexVal(c) < 0) {
            return Result::kChar;
        }
        ++digits;
    }
    if (digits != expected) {
        return Result::kLen;
    }

    memset(frame, 0, DEEP_DOG_POV_FRAME_STRIDE * DEEP_DOG_POV_MAX_ROWS);

    size_t d = 0;
    const int per_row = cols / 4;
    for (int y = 0; y < rows; ++y) {
        for (int i = 0; i < per_row; ++i) {
            while (d < len) {
                const char c = hex[d];
                if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
                    ++d;
                    continue;
                }
                break;
            }
            if (d >= len) {
                return Result::kLen;
            }
            const int v = HexVal(hex[d++]);
            if (v < 0) {
                return Result::kChar;
            }
            for (int k = 0; k < 4; ++k) {
                const int x = i * 4 + k;
                if (v & (1 << (3 - k))) {
                    frame[y * DEEP_DOG_POV_FRAME_STRIDE + x] = 1;
                }
            }
        }
    }
    return Result::kOk;
}

}  // namespace pov_bitmap

#endif  // DEEP_DOG_POV_ENABLE
