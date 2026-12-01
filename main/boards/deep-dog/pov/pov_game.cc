#include "config.h"

#if DEEP_DOG_POV_ENABLE

#include "pov/pov_game.h"

#include <esp_random.h>

#include <cstdio>

namespace {

constexpr int kMaxBalls = 32;

}  // namespace

void PovGame::SetField(int length) {
    length_ = length > 0 ? length : DEEP_DOG_POV_MAX_ROWS;
    for (auto& b : balls_) {
        if (b.pos >= length_) {
            b.pos = length_ - 1;
        }
    }
}

void PovGame::Start(int total, int speed, uint32_t now_ms) {
    if (total < 5) {
        total = 5;
    }
    if (total > 25) {
        total = 25;
    }
    total_ = total;
    SetSpeed(speed);
    spawned_ = 0;
    cleared_ = 0;
    balls_.clear();
    won_ = false;
    lost_ = false;
    active_ = true;
    timers_init_ = true;
    last_step_ms_ = now_ms;
    flash_pos_ = -1;
    flash_until_ms_ = 0;
    shot_active_ = false;
    shot_pos_ = -1;
    shot_last_ms_ = 0;
    SetResult("none");
    SpawnOne();  /* 开局立刻出现第一颗，避免语音“发射”时场上无球 */
}

void PovGame::Stop() {
    active_ = false;
    balls_.clear();
    won_ = false;
    lost_ = false;
    timers_init_ = false;
    shot_active_ = false;
    shot_pos_ = -1;
    SetResult("none");
}

void PovGame::SetSpeed(int level) {
    if (level < 1) {
        level = 1;
    }
    if (level > 5) {
        level = 5;
    }
    speed_ = level;
}

int PovGame::StepMs() const {
    static const int kMs[5] = {DEEP_DOG_POV_GAME_SPEED_1_MS, DEEP_DOG_POV_GAME_SPEED_2_MS,
                               DEEP_DOG_POV_GAME_SPEED_3_MS, DEEP_DOG_POV_GAME_SPEED_4_MS,
                               DEEP_DOG_POV_GAME_SPEED_5_MS};
    return kMs[speed_ - 1];
}

void PovGame::SetResult(const char* r) {
    snprintf(last_result_, sizeof(last_result_), "%s", r ? r : "none");
}

void PovGame::SpawnOne() {
    if (static_cast<int>(balls_.size()) >= kMaxBalls) {
        return;
    }
    Ball b;
    b.pos = 0;  /* 远端 */
    b.c1 = static_cast<uint8_t>(esp_random() % DEEP_DOG_POV_GAME_COLOR_COUNT);
    b.c2 = b.c1;
    b.stacked = false;
    balls_.push_back(b);  /* 队尾：pos 最小 */
    ++spawned_;
}

void PovGame::Update(uint32_t now_ms) {
    if (!active_) {
        return;
    }
    if (!timers_init_) {
        timers_init_ = true;
        last_step_ms_ = now_ms;
    }

    /* 来球爬行：最近（pos 最大）在前，后球不能越过前球 */
    if (static_cast<int32_t>(now_ms - last_step_ms_) >= StepMs()) {
        last_step_ms_ = now_ms;
        int limit = length_ - 1;
        for (auto& b : balls_) {
            int np = b.pos + 1;
            if (np > limit) {
                np = limit;
            }
            if (np < b.pos) {
                np = b.pos;
            }
            b.pos = np;
            limit = b.pos - 1;
        }
        if (!balls_.empty() && balls_.front().pos >= length_ - 1) {
            lost_ = true;
            active_ = false;
            shot_active_ = false;
            SetResult("lost");
            return;
        }
    }

    /* 连续队列：队尾离开 pos0 就补一颗（直到 total） */
    if (spawned_ < total_ && (balls_.empty() || balls_.back().pos >= 1)) {
        SpawnOne();
    }

    /* 发射体：从近端向远端，每 ShotStepMs 前进 ShotLedsPerStep 格 */
    if (shot_active_ && static_cast<int32_t>(now_ms - shot_last_ms_) >= ShotStepMs()) {
        shot_last_ms_ = now_ms;
        shot_pos_ -= ShotLedsPerStep();
        if (shot_pos_ < 0) {
            shot_active_ = false;
            SetResult("miss");
        } else if (!balls_.empty() && shot_pos_ <= balls_.front().pos) {
            ResolveShot(now_ms);
        }
    }
}

void PovGame::ResolveShot(uint32_t now_ms) {
    shot_active_ = false;
    if (balls_.empty()) {
        SetResult("miss");
        return;
    }
    Ball& b = balls_.front();
    const int hit = b.pos;
    flash_pos_ = hit;
    flash_until_ms_ = now_ms + 250;

    const bool match = (b.c1 == shot_color_) || (b.stacked && b.c2 == shot_color_);
    if (match) {
        balls_.erase(balls_.begin());
        ++cleared_;
        SetResult("clear");
        if (cleared_ >= total_ && balls_.empty()) {
            won_ = true;
            active_ = false;
        }
    } else {
        b.c2 = shot_color_;
        b.stacked = true;
        SetResult("stack");
    }
}

PovGame::ShotResult PovGame::Shoot(int color_index, uint32_t now_ms) {
    ShotResult r;
    r.total = total_;
    r.cleared = cleared_;
    r.left = static_cast<int>(balls_.size());

    if (!active_) {
        r.result = won_ ? "won" : (lost_ ? "lost" : "inactive");
        return r;
    }
    if (shot_active_) {
        r.result = "busy";
        return r;
    }
    if (balls_.empty()) {
        SetResult("miss");
        r.result = "miss";
        return r;
    }

    shot_active_ = true;
    shot_pos_ = length_ - 1;
    shot_color_ = static_cast<uint8_t>(color_index);
    shot_last_ms_ = now_ms;
    SetResult("fire");
    r.result = "fire";
    return r;
}

int PovGame::NearestPos() const {
    return balls_.empty() ? -1 : balls_.front().pos;
}

int PovGame::NearestColor() const {
    return balls_.empty() ? -1 : balls_.front().c1;
}

bool PovGame::HitFlash(uint32_t now_ms, int* pos) const {
    if (static_cast<int32_t>(flash_until_ms_ - now_ms) <= 0 || flash_pos_ < 0) {
        return false;
    }
    if (pos) {
        *pos = flash_pos_;
    }
    return true;
}

#endif  // DEEP_DOG_POV_ENABLE
