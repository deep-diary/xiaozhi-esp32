#include "config.h"

#if DEEP_DOG_POV_ENABLE

#include "pov/pov_init.h"

#include <esp_log.h>

#include <string>

#include "application.h"
#include "pov/pov_engine.h"

#define TAG "pov_init"

namespace {

PovEngine* g_engine = nullptr;

}  // namespace

void DeepDogPovInit(void) {
    if (g_engine) {
        return;
    }
    if (DEEP_DOG_POV_STRIP0_GPIO == GPIO_NUM_NC || DEEP_DOG_POV_STRIP0_COUNT <= 0) {
        ESP_LOGW(TAG, "POV enabled but GPIO/count unset - skip");
        return;
    }

    g_engine = new PovEngine();
    if (!g_engine->Init(static_cast<int>(DEEP_DOG_POV_STRIP0_GPIO), DEEP_DOG_POV_STRIP0_COUNT)) {
        ESP_LOGE(TAG, "POV engine init failed");
        delete g_engine;
        g_engine = nullptr;
        return;
    }

    g_engine->SetAnnounceCallback([](const std::string& text) {
        Application::GetInstance().Schedule([text]() {
            Application::GetInstance().WakeWordInvoke(text);
        });
    });
    /* 识音亮灯：拿到 AudioService 的麦克风电平/采样（POV-07） */
    g_engine->SetAudioService(&Application::GetInstance().GetAudioService());

    g_engine->Start();
    g_engine->SetMode(DEEP_DOG_POV_DEFAULT_MODE_NAME);
    ESP_LOGI(TAG, "POV ready (gpio=%d count=%d)", static_cast<int>(DEEP_DOG_POV_STRIP0_GPIO),
             DEEP_DOG_POV_STRIP0_COUNT);
}

PovEngine* DeepDogPovGetEngine(void) {
    return g_engine;
}

void DeepDogPovSetImuSwitch(DeepDogImuSwitch* sw) {
    if (g_engine) {
        g_engine->SetImuSwitch(sw);
    }
}

#endif  // DEEP_DOG_POV_ENABLE
