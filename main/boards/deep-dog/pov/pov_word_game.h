#pragma once

#include <cstdint>

/**
 * 猜单词状态机（纯逻辑、无渲染依赖）。
 * 规则：docs/requirements/pov/POV-06-teaching-modes.md
 */
class PovWordGame {
public:
    struct Result {
        const char* result = "inactive"; /* next / retry / reveal / inactive */
        int round = 0;
        int score = 0;
        int streak = 0;
        bool revealed = false;
    };

    void Start(uint32_t now_ms);
    void Stop();

    /** correct=true 判对→换词；false 计错，连错 3 次返回 reveal（保留同词）。 */
    Result Answer(bool correct);
    /** 讲解完毕/跳过：换下一词并清零连错。 */
    Result Next();

    bool Active() const { return active_; }
    int Round() const { return round_; }
    int Score() const { return score_; }
    int Streak() const { return streak_; }
    bool Revealed() const { return revealed_; }
    const char* Word() const;
    const char* Meaning() const;
    int Index() const { return index_; }

private:
    void PickNext();
    Result Snapshot(const char* result) const;

    bool active_ = false;
    int round_ = 0;
    int score_ = 0;
    int streak_ = 0;
    int index_ = -1;
    bool revealed_ = false;
    uint32_t last_ms_ = 0;
};
