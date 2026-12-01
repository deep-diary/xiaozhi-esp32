#include "config.h"

#if DEEP_DOG_POV_ENABLE

#include "pov/pov_word_game.h"

#include <esp_random.h>

#include "pov/pov_words.h"

void PovWordGame::Start(uint32_t now_ms) {
    active_ = true;
    round_ = 1;
    score_ = 0;
    streak_ = 0;
    revealed_ = false;
    last_ms_ = now_ms;
    index_ = -1;
    PickNext();
}

void PovWordGame::Stop() {
    active_ = false;
    revealed_ = false;
    streak_ = 0;
}

void PovWordGame::PickNext() {
    if (kPovWordCount <= 0) {
        index_ = -1;
        return;
    }
    int next = static_cast<int>(esp_random() % static_cast<uint32_t>(kPovWordCount));
    /* 避免连续两次同一个词 */
    if (kPovWordCount > 1 && next == index_) {
        next = (next + 1) % kPovWordCount;
    }
    index_ = next;
}

PovWordGame::Result PovWordGame::Snapshot(const char* result) const {
    Result r;
    r.result = result;
    r.round = round_;
    r.score = score_;
    r.streak = streak_;
    r.revealed = revealed_;
    return r;
}

PovWordGame::Result PovWordGame::Answer(bool correct) {
    if (!active_) {
        return Snapshot("inactive");
    }
    if (correct) {
        ++score_;
        ++round_;
        streak_ = 0;
        revealed_ = false;
        PickNext();
        return Snapshot("next");
    }
    ++streak_;
    if (streak_ >= 3) {
        revealed_ = true;
        return Snapshot("reveal");
    }
    return Snapshot("retry");
}

PovWordGame::Result PovWordGame::Next() {
    if (!active_) {
        return Snapshot("inactive");
    }
    ++round_;
    streak_ = 0;
    revealed_ = false;
    PickNext();
    return Snapshot("next");
}

const char* PovWordGame::Word() const {
    if (index_ < 0 || index_ >= kPovWordCount) {
        return "";
    }
    return kPovWordBank[index_].en;
}

const char* PovWordGame::Meaning() const {
    if (index_ < 0 || index_ >= kPovWordCount) {
        return "";
    }
    return kPovWordBank[index_].zh;
}

#endif  // DEEP_DOG_POV_ENABLE
