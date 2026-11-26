#pragma once

#include "touch_btn/touch_app.h"

/** 摇摇棒触摸应用：3 键快捷操作（断网也能演示）。需求：POV-03。 */
class TouchAppPov : public ITouchApp {
public:
    const char* Name() const override { return "pov"; }
    void OnEvent(const TouchEvent& ev) override;
};
