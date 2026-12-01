#pragma once

#include <cstdint>
#include <vector>

#include "pov/pov_config.h"

/**
 * 彩球消消乐状态机（一维静态场：1 颗灯珠 = 1 颗球，与渲染/硬件解耦）。
 * 规则：docs/requirements/pov/POV-02-render-modes.md §模式 10。
 */
class PovGame {
public:
    struct Ball {
        int pos = 0;          /* 0=远端（生成端），length-1=近端（失败线） */
        uint8_t c1 = 0;       /* 颜色下标（kPovColors 前 6 个） */
        uint8_t c2 = 0;       /* 叠加色 */
        bool stacked = false;
    };

    struct ShotResult {
        const char* result = "inactive";  /* fire / busy / miss / won / lost / inactive / error */
        int cleared = 0;
        int total = 0;
        int left = 0;
    };

    void SetField(int length);
    void Start(int total, int speed, uint32_t now_ms);
    void Stop();
    void Update(uint32_t now_ms);

    bool Active() const { return active_; }
    bool Won() const { return won_; }
    bool Lost() const { return lost_; }
    int Total() const { return total_; }
    int Cleared() const { return cleared_; }
    int Spawned() const { return spawned_; }
    int Speed() const { return speed_; }
    /** 当前档位的每格耗时（ms），供状态 JSON 与测试断言 */
    int StepMsValue() const { return StepMs(); }
    void SetSpeed(int level);

    ShotResult Shoot(int color_index, uint32_t now_ms);

    const std::vector<Ball>& Balls() const { return balls_; }
    int NearestPos() const;
    int NearestColor() const;
    bool HitFlash(uint32_t now_ms, int* pos) const;

    /* 发射体（从近端飞向最近球） */
    bool ShotActive() const { return shot_active_; }
    int ShotPos() const { return shot_pos_; }
    int ShotColor() const { return shot_color_; }
    const char* LastResult() const { return last_result_; }

private:
    int StepMs() const;
    static int ShotStepMs() { return 60; }   /* 发射体每格耗时（比来球快） */
    static int ShotLedsPerStep() { return 2; }
    void SpawnOne();
    void ResolveShot(uint32_t now_ms);
    void SetResult(const char* r);

    int length_ = DEEP_DOG_POV_MAX_ROWS;
    bool active_ = false;
    bool won_ = false;
    bool lost_ = false;
    bool timers_init_ = false;
    int total_ = DEEP_DOG_POV_GAME_DEFAULT_TOTAL;
    int speed_ = DEEP_DOG_POV_GAME_DEFAULT_SPEED;
    int spawned_ = 0;
    int cleared_ = 0;
    uint32_t last_step_ms_ = 0;
    std::vector<Ball> balls_;  /* 按 pos 降序：最近（pos 最大）在前 */

    int flash_pos_ = -1;
    uint32_t flash_until_ms_ = 0;

    bool shot_active_ = false;
    int shot_pos_ = -1;
    uint8_t shot_color_ = 0;
    uint32_t shot_last_ms_ = 0;
    char last_result_[8] = "none";
};
