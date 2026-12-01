#include "config.h"

#if DEEP_DOG_POV_ENABLE

#include "pov/pov_icons.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <strings.h>

namespace pov_icons {
namespace {

constexpr int kStride = DEEP_DOG_POV_FRAME_STRIDE;

inline void Put(uint8_t* f, int rows, int cols, int x, int y, uint8_t idx) {
    if (static_cast<unsigned>(x) < static_cast<unsigned>(cols) &&
        static_cast<unsigned>(y) < static_cast<unsigned>(rows)) {
        f[y * kStride + x] = idx;
    }
}

inline uint8_t Add(Palette* p, PovRgb color) {
    if (!p) {
        return 0;
    }
    if (p->n <= 0) {
        p->c[0] = {0, 0, 0};
        p->n = 1;
    }
    if (p->n >= 8) {
        return 7;
    }
    p->c[p->n] = color;
    return static_cast<uint8_t>(p->n++);
}

template <typename Fn>
inline void ForEach(int rows, int cols, Fn fn) {
    for (int y = 0; y < rows; ++y) {
        const float v = (y + 0.5f) / static_cast<float>(rows);
        for (int x = 0; x < cols; ++x) {
            const float u = (x + 0.5f) / static_cast<float>(cols);
            fn(x, y, u, v);
        }
    }
}

inline float DistToSeg(float px, float py, float ax, float ay, float bx, float by) {
    const float dx = bx - ax;
    const float dy = by - ay;
    const float len2 = dx * dx + dy * dy;
    float t = len2 > 1e-6f ? ((px - ax) * dx + (py - ay) * dy) / len2 : 0.0f;
    t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
    const float cx = ax + t * dx;
    const float cy = ay + t * dy;
    return sqrtf((px - cx) * (px - cx) + (py - cy) * (py - cy));
}

inline bool NameIs(const char* name, const char* en, const char* zh, const char* alias = nullptr) {
    if (!name) {
        return false;
    }
    if (strcasecmp(name, en) == 0 || strcmp(name, zh) == 0) {
        return true;
    }
    return alias && strcmp(name, alias) == 0;
}

void RenderHeart(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t ink = Add(pal, {255, 20, 60});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float hx = (u - 0.5f) * 2.7f;
        const float hy = (0.56f - v) * 2.7f;
        const float a = hx * hx + hy * hy - 1.0f;
        if (a * a * a - hx * hx * hy * hy * hy <= 0.0f) {
            Put(f, rows, cols, x, y, ink);
        }
    });
}

void RenderStar(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t ink = Add(pal, {255, 210, 0});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float dx = u - 0.5f;
        const float dy = 0.5f - v;
        const float ang = atan2f(dy, dx) - 1.5707963f;
        const float r = sqrtf(dx * dx + dy * dy);
        if (r < 0.20f + 0.18f * cosf(5.0f * ang)) {
            Put(f, rows, cols, x, y, ink);
        }
    });
}

void RenderFlower(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t stem = Add(pal, {0, 180, 60});
    const uint8_t petal = Add(pal, {255, 80, 140});
    const uint8_t core = Add(pal, {255, 210, 0});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        if (fabsf(u - 0.5f) < 0.028f && v > 0.48f && v < 0.94f) {
            Put(f, rows, cols, x, y, stem);
            return;
        }
        const float lx = (u - 0.58f) / 0.10f;
        const float ly = (v - 0.72f) / 0.045f;
        if (lx * lx + ly * ly <= 1.0f) {
            Put(f, rows, cols, x, y, stem);
            return;
        }
        for (int k = 0; k < 6; ++k) {
            const float ang = k * 1.0471976f;
            const float cx = 0.5f + 0.20f * cosf(ang);
            const float cy = 0.40f + 0.20f * sinf(ang);
            const float dx = u - cx;
            const float dy = v - cy;
            if (dx * dx + dy * dy < 0.019f) {
                Put(f, rows, cols, x, y, petal);
                break;
            }
        }
        const float dx = u - 0.5f;
        const float dy = v - 0.40f;
        if (dx * dx + dy * dy < 0.014f) {
            Put(f, rows, cols, x, y, core);
        }
    });
}

void RenderSun(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t core = Add(pal, {255, 210, 0});
    const uint8_t ray = Add(pal, {255, 120, 0});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float dx = u - 0.5f;
        const float dy = v - 0.5f;
        if (dx * dx + dy * dy < 0.038f) {
            Put(f, rows, cols, x, y, core);
            return;
        }
        for (int k = 0; k < 8; ++k) {
            const float ang = k * 0.7853982f;
            const float cx = 0.5f + 0.32f * cosf(ang);
            const float cy = 0.5f + 0.32f * sinf(ang);
            const float rx = u - cx;
            const float ry = v - cy;
            if (rx * rx + ry * ry < 0.0035f) {
                Put(f, rows, cols, x, y, ray);
                break;
            }
        }
    });
}

void RenderRainbow(uint8_t* f, int rows, int cols, Palette* pal) {
    static const PovRgb kBand[7] = {
        {255, 0, 0}, {255, 140, 0}, {255, 230, 0}, {0, 220, 80},
        {0, 160, 255}, {80, 80, 255}, {170, 0, 255},
    };
    uint8_t idx[7];
    for (int i = 0; i < 7; ++i) {
        idx[i] = Add(pal, kBand[i]);
    }
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float dx = u - 0.5f;
        const float dy = v - 1.02f;
        const float r = sqrtf(dx * dx + dy * dy);
        for (int i = 0; i < 7; ++i) {
            const float r0 = 0.30f + 0.042f * i;
            if (r >= r0 && r < r0 + 0.042f) {
                Put(f, rows, cols, x, y, idx[i]);
                break;
            }
        }
    });
}

void RenderFish(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t body = Add(pal, {0, 150, 255});
    const uint8_t tail = Add(pal, {255, 140, 0});
    const uint8_t eye = Add(pal, {0, 0, 0});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float bx = (u - 0.42f) / 0.22f;
        const float by = (v - 0.5f) / 0.14f;
        if (bx * bx + by * by <= 1.0f) {
            Put(f, rows, cols, x, y, body);
        }
        if (u > 0.62f && u < 0.82f && fabsf(v - 0.5f) < (0.82f - u) * 0.55f) {
            Put(f, rows, cols, x, y, tail);
        }
        const float ex = u - 0.32f;
        const float ey = v - 0.45f;
        if (ex * ex + ey * ey < 0.0012f) {
            Put(f, rows, cols, x, y, eye);
        }
    });
}

void RenderSmiley(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t face = Add(pal, {255, 210, 0});
    const uint8_t ink = Add(pal, {20, 20, 20});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float dx = u - 0.5f;
        const float dy = v - 0.5f;
        if (dx * dx + dy * dy <= 0.168f) {
            Put(f, rows, cols, x, y, face);
        }
        for (int s = -1; s <= 1; s += 2) {
            const float ex = u - (0.5f + s * 0.13f);
            const float ey = v - 0.40f;
            if (ex * ex + ey * ey < 0.0026f) {
                Put(f, rows, cols, x, y, ink);
            }
        }
        const float mx = u - 0.5f;
        const float my = v - 0.50f;
        const float mr = sqrtf(mx * mx + my * my);
        if (v > 0.55f && mr > 0.19f && mr < 0.235f && fabsf(mx) < 0.17f) {
            Put(f, rows, cols, x, y, ink);
        }
    });
}

void RenderPaw(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t ink = Add(pal, {255, 110, 170});
    const float toes[4][2] = {{0.32f, 0.38f}, {0.44f, 0.29f}, {0.56f, 0.29f}, {0.68f, 0.38f}};
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        for (int i = 0; i < 4; ++i) {
            const float dx = u - toes[i][0];
            const float dy = v - toes[i][1];
            if (dx * dx + dy * dy < 0.0055f) {
                Put(f, rows, cols, x, y, ink);
                return;
            }
        }
        const float px = (u - 0.5f) / 0.17f;
        const float py = (v - 0.66f) / 0.13f;
        if (px * px + py * py <= 1.0f) {
            Put(f, rows, cols, x, y, ink);
        }
    });
}

void RenderTrophy(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t gold = Add(pal, {255, 200, 30});
    const uint8_t deep = Add(pal, {200, 140, 0});
    const uint8_t star = Add(pal, {255, 255, 220});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        if (fabsf(u - 0.5f) < 0.17f && v > 0.20f && v < 0.52f) {
            Put(f, rows, cols, x, y, gold);
        }
        for (int s = -1; s <= 1; s += 2) {
            const float hx = u - (0.5f + s * 0.20f);
            const float hy = v - 0.32f;
            const float r = sqrtf(hx * hx + hy * hy);
            if (r > 0.075f && r < 0.105f && fabsf(u - 0.5f) > 0.15f) {
                Put(f, rows, cols, x, y, deep);
            }
        }
        if (fabsf(u - 0.5f) < 0.04f && v >= 0.52f && v < 0.66f) {
            Put(f, rows, cols, x, y, deep);
        }
        if (fabsf(u - 0.5f) < 0.13f && v >= 0.66f && v < 0.73f) {
            Put(f, rows, cols, x, y, gold);
        }
        const float sx = u - 0.5f;
        const float sy = v - 0.34f;
        const float sang = atan2f(0.34f - v, sx) - 1.5707963f;
        const float sr = sqrtf(sx * sx + sy * sy);
        if (sr < 0.035f + 0.035f * cosf(5.0f * sang)) {
            Put(f, rows, cols, x, y, star);
        }
    });
}

void RenderCheck(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t green = Add(pal, {0, 220, 90});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float d = std::min(DistToSeg(u, v, 0.20f, 0.52f, 0.42f, 0.74f),
                                 DistToSeg(u, v, 0.42f, 0.74f, 0.82f, 0.26f));
        if (d < 0.085f) {
            Put(f, rows, cols, x, y, green);
        }
    });
}

void RenderCross(uint8_t* f, int rows, int cols, Palette* pal) {
    const uint8_t red = Add(pal, {255, 60, 60});
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float d = std::min(DistToSeg(u, v, 0.26f, 0.26f, 0.74f, 0.74f),
                                 DistToSeg(u, v, 0.74f, 0.26f, 0.26f, 0.74f));
        if (d < 0.085f) {
            Put(f, rows, cols, x, y, red);
        }
    });
}

}  // namespace

bool Known(const char* name) {
    if (!name) {
        return false;
    }
    return NameIs(name, "flower", "花", "花朵") || NameIs(name, "heart", "心", "爱心") ||
           NameIs(name, "star", "星", "星星") || NameIs(name, "sun", "太阳") ||
           NameIs(name, "rainbow", "彩虹") || NameIs(name, "fish", "鱼", "小鱼") ||
           NameIs(name, "smiley", "笑脸", "笑") || NameIs(name, "dog_paw", "爪印", "狗爪") ||
           NameIs(name, "paw", "爪印") || NameIs(name, "trophy", "奖杯") ||
           NameIs(name, "check", "对勾", "对") || NameIs(name, "ok", "对", "✓") ||
           NameIs(name, "cross", "叉号", "叉") || NameIs(name, "x", "叉", "✗");
}

bool Render(const char* name, uint8_t* frame, int rows, int cols, Palette* pal) {
    if (!name || !frame || !pal) {
        return false;
    }
    pal->n = 0;
    pal->c[0] = {0, 0, 0};
    pal->n = 1;

    if (NameIs(name, "flower", "花", "花朵")) {
        RenderFlower(frame, rows, cols, pal);
    } else if (NameIs(name, "heart", "心", "爱心")) {
        RenderHeart(frame, rows, cols, pal);
    } else if (NameIs(name, "star", "星", "星星")) {
        RenderStar(frame, rows, cols, pal);
    } else if (NameIs(name, "sun", "太阳")) {
        RenderSun(frame, rows, cols, pal);
    } else if (NameIs(name, "rainbow", "彩虹")) {
        RenderRainbow(frame, rows, cols, pal);
    } else if (NameIs(name, "fish", "鱼", "小鱼")) {
        RenderFish(frame, rows, cols, pal);
    } else if (NameIs(name, "smiley", "笑脸", "笑")) {
        RenderSmiley(frame, rows, cols, pal);
    } else if (NameIs(name, "dog_paw", "爪印", "狗爪") || NameIs(name, "paw", "爪印")) {
        RenderPaw(frame, rows, cols, pal);
    } else if (NameIs(name, "trophy", "奖杯")) {
        RenderTrophy(frame, rows, cols, pal);
    } else if (NameIs(name, "check", "对勾", "对") || NameIs(name, "ok", "对", "✓")) {
        RenderCheck(frame, rows, cols, pal);
    } else if (NameIs(name, "cross", "叉号", "叉") || NameIs(name, "x", "叉", "✗")) {
        RenderCross(frame, rows, cols, pal);
    } else {
        return false;
    }
    return true;
}

void RenderFace(Face face, uint8_t* frame, int rows, int cols, Palette* pal) {
    RenderFaceAt(face, frame, rows, cols, 0, 0, cols, rows, pal);
}

void RenderFaceAt(Face face, uint8_t* frame, int rows, int cols, int x0, int y0, int w, int h,
                  Palette* pal) {
    if (!frame || !pal || w <= 0 || h <= 0) {
        return;
    }
    pal->n = 0;
    pal->c[0] = {0, 0, 0};
    pal->n = 1;
    const uint8_t skin = Add(pal, {255, 210, 0});
    const uint8_t ink = Add(pal, {20, 20, 20});
    const uint8_t blue = Add(pal, {60, 160, 255});
    const uint8_t star = Add(pal, {255, 255, 255});

    ForEach(h, w, [&](int x, int y, float u, float v) {
        const int px = x0 + x;
        const int py = y0 + y;
        const float dx = u - 0.5f;
        const float dy = v - 0.5f;
        if (dx * dx + dy * dy <= 0.168f) {
            Put(frame, rows, cols, px, py, skin);
        }
        switch (face) {
            case Face::kSmile: {
                for (int s = -1; s <= 1; s += 2) {
                    const float ex = u - (0.5f + s * 0.13f);
                    const float ey = v - 0.40f;
                    if (ex * ex + ey * ey < 0.0024f) {
                        Put(frame, rows, cols, px, py, ink);
                    }
                }
                const float mx = u - 0.5f;
                const float my = v - 0.50f;
                const float mr = sqrtf(mx * mx + my * my);
                if (v > 0.55f && mr > 0.19f && mr < 0.235f && fabsf(mx) < 0.17f) {
                    Put(frame, rows, cols, px, py, ink);
                }
                break;
            }
            case Face::kWink: {
                const float ex = u - 0.37f;
                const float ey = v - 0.40f;
                if (ex * ex + ey * ey < 0.0024f) {
                    Put(frame, rows, cols, px, py, ink);
                }
                if (fabsf(v - 0.40f) < 0.015f && fabsf(u - 0.63f) < 0.055f) {
                    Put(frame, rows, cols, px, py, ink);
                }
                const float sx = u - 0.78f;
                const float sy = 0.26f - v;
                const float sa = atan2f(sy, sx) - 1.5707963f;
                const float sr = sqrtf(sx * sx + sy * sy);
                if (sr < 0.02f + 0.03f * cosf(5.0f * sa)) {
                    Put(frame, rows, cols, px, py, star);
                }
                const float mx = u - 0.5f;
                const float my = v - 0.50f;
                const float mr = sqrtf(mx * mx + my * my);
                if (v > 0.55f && mr > 0.19f && mr < 0.235f && fabsf(mx) < 0.17f) {
                    Put(frame, rows, cols, px, py, ink);
                }
                break;
            }
            case Face::kWow: {
                for (int s = -1; s <= 1; s += 2) {
                    const float ex = u - (0.5f + s * 0.13f);
                    const float ey = v - 0.40f;
                    if (ex * ex + ey * ey < 0.0032f) {
                        Put(frame, rows, cols, px, py, ink);
                    }
                }
                const float mx = u - 0.5f;
                const float my = v - 0.66f;
                const float mr = sqrtf(mx * mx + my * my);
                if (mr > 0.055f && mr < 0.095f) {
                    Put(frame, rows, cols, px, py, ink);
                }
                break;
            }
            case Face::kSad: {
                for (int s = -1; s <= 1; s += 2) {
                    const float ex = u - (0.5f + s * 0.13f);
                    const float ey = v - 0.42f;
                    if (ex * ex + ey * ey < 0.0024f) {
                        Put(frame, rows, cols, px, py, ink);
                    }
                }
                const float mx = u - 0.5f;
                const float my = v - 0.48f;
                const float mr = sqrtf(mx * mx + my * my);
                if (v < 0.48f && mr > 0.17f && mr < 0.215f && fabsf(mx) < 0.15f) {
                    Put(frame, rows, cols, px, py, ink);
                }
                const float tx = u - 0.66f;
                const float ty = v - 0.62f;
                if (tx * tx + ty * ty < 0.0012f) {
                    Put(frame, rows, cols, px, py, blue);
                }
                break;
            }
            default:
                break;
        }
    });
}

void RenderFireworks(int phase, uint8_t* frame, int rows, int cols, Palette* pal) {
    if (!frame || !pal) {
        return;
    }
    pal->n = 0;
    pal->c[0] = {0, 0, 0};
    pal->n = 1;
    const uint8_t colors[5] = {
        Add(pal, {255, 60, 60}), Add(pal, {255, 220, 0}), Add(pal, {0, 220, 255}),
        Add(pal, {80, 255, 120}), Add(pal, {220, 120, 255}),
    };
    const uint8_t white = Add(pal, {255, 255, 255});

    const int p = phase & 3;
    ForEach(rows, cols, [&](int x, int y, float u, float v) {
        const float dx = u - 0.5f;
        const float dy = v - 0.5f;
        if (dx * dx + dy * dy < 0.0009f) {
            Put(frame, rows, cols, x, y, white);
        }
        for (int k = 0; k < 12; ++k) {
            const float ang = k * 0.5235988f + p * 0.13f;
            const float rr = 0.12f + 0.065f * p;
            const float cx = 0.5f + rr * cosf(ang);
            const float cy = 0.5f + rr * sinf(ang);
            const float rx = u - cx;
            const float ry = v - cy;
            const float rad = 0.020f + 0.004f * ((k + p) % 3);
            if (rx * rx + ry * ry < rad * rad) {
                Put(frame, rows, cols, x, y, colors[(k + p) % 5]);
            }
        }
    });
}

}  // namespace pov_icons

#endif  // DEEP_DOG_POV_ENABLE
