#include "config.h"

#if DEEP_DOG_TOUCH_APP_POV_ENABLE

#include "touch_btn/apps/touch_app_pov.h"

#include "pov/pov_engine.h"
#include "pov/pov_init.h"

void TouchAppPov::OnEvent(const TouchEvent& ev) {
    PovEngine* engine = DeepDogPovGetEngine();
    if (!engine) {
        return;
    }
    switch (ev.event) {
        case TouchButtonEvent::kShortPress:
            switch (ev.button_id) {
                case 1:
                    engine->NextMode();
                    break;
                case 2:
                    engine->NextColor();
                    break;
                case 3:
                    engine->CycleInterval();
                    break;
                default:
                    break;
            }
            break;
        case TouchButtonEvent::kLongPress:
            switch (ev.button_id) {
                case 1:
                    engine->NextBrightness();
                    break;
                case 2:
                    engine->ToggleGame();
                    break;
                case 3:
                    engine->ToggleFlipRows();
                    break;
                default:
                    break;
            }
            break;
        default:
            break;
    }
}

#endif  // DEEP_DOG_TOUCH_APP_POV_ENABLE
