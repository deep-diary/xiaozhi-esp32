#pragma once

#include <cstdint>

/**
 * 猜单词词库：只用 A-Z，且每个单词 ≤ 8 个字母（一屏一页，无需分页）。
 * 需求：docs/requirements/pov/POV-06-teaching-modes.md
 */
struct PovWord {
    const char* en;  /* 棒子上显示（大写） */
    const char* zh;  /* 中文意思，仅返回给云端判分/讲解，不上屏 */
};

inline constexpr PovWord kPovWordBank[] = {
    {"CAT", "猫"},        {"DOG", "狗"},      {"PIG", "猪"},       {"COW", "奶牛"},
    {"BIRD", "鸟"},       {"FISH", "鱼"},     {"BEAR", "熊"},      {"LION", "狮子"},
    {"DUCK", "鸭子"},     {"FROG", "青蛙"},   {"MILK", "牛奶"},    {"CAKE", "蛋糕"},
    {"RICE", "米饭"},     {"EGG", "鸡蛋"},    {"BREAD", "面包"},   {"APPLE", "苹果"},
    {"PEAR", "梨"},       {"GRAPE", "葡萄"},  {"LEMON", "柠檬"},   {"BANANA", "香蕉"},
    {"ORANGE", "橙子"},   {"RED", "红色"},    {"BLUE", "蓝色"},    {"GREEN", "绿色"},
    {"BOOK", "书"},       {"PEN", "钢笔"},    {"BAG", "书包"},     {"SUN", "太阳"},
    {"MOON", "月亮"},     {"STAR", "星星"},
};

inline constexpr int kPovWordCount =
    static_cast<int>(sizeof(kPovWordBank) / sizeof(kPovWordBank[0]));
