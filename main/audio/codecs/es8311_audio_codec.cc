#include "es8311_audio_codec.h"

#include <esp_log.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#define TAG "Es8311AudioCodec"

/* 需求：docs/requirements/audio/A01（deep-dog）。
 * ES8311 只在构造时 open 一次：任一次 I2C 读写失败都会让 es8311_codec_new 返回 NULL，
 * 本次开机永久静音且只有一条 log，表现为“能连上、就是喊不醒”。这里做重试 + 总线复位。 */
#ifndef ES8311_INIT_RETRY_COUNT
#define ES8311_INIT_RETRY_COUNT 4
#endif
#ifndef ES8311_INIT_RETRY_GAP_MS
#define ES8311_INIT_RETRY_GAP_MS 50
#endif

Es8311AudioCodec::Es8311AudioCodec(void* i2c_master_handle, i2c_port_t i2c_port, int input_sample_rate, int output_sample_rate,
    gpio_num_t mclk, gpio_num_t bclk, gpio_num_t ws, gpio_num_t dout, gpio_num_t din,
    gpio_num_t pa_pin, uint8_t es8311_addr, bool use_mclk, bool pa_inverted) {
    duplex_ = true; // 是否双工
    input_reference_ = false; // 是否使用参考输入，实现回声消除
    input_channels_ = 1; // 输入通道数
    input_sample_rate_ = input_sample_rate;
    output_sample_rate_ = output_sample_rate;
    pa_pin_ = pa_pin;
    pa_inverted_ = pa_inverted;
    input_gain_ = 30;

    assert(input_sample_rate_ == output_sample_rate_);
    CreateDuplexChannels(mclk, bclk, ws, dout, din);

    // Do initialize of related interface: data_if, ctrl_if and gpio_if
    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = I2S_NUM_0,
        .rx_handle = rx_handle_,
        .tx_handle = tx_handle_,
    };
    data_if_ = audio_codec_new_i2s_data(&i2s_cfg);
    assert(data_if_ != NULL);

    // Output
    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = i2c_port,
        .addr = es8311_addr,
        .bus_handle = i2c_master_handle,
    };
    ctrl_if_ = audio_codec_new_i2c_ctrl(&i2c_cfg);
    assert(ctrl_if_ != NULL);

    gpio_if_ = audio_codec_new_gpio();
    assert(gpio_if_ != NULL);

    /* 注：ES8311 无硬复位脚。实测“MCU 复位后麦克风全 0”这一状态，寄存器读完是正常的
     * （00=80 0d=01 0e=02 14=1a 16=05 17=bf ...），且寄存器级掉电/复位（00=0x00→0x1F）无法恢复，
     * 只有真正断电才恢复 → 属模拟域/硬件侧问题，软件不做无效复位；仅保留首开寄存器打印便于现场定位。 */

    es8311_codec_cfg_t es8311_cfg = {};
    es8311_cfg.ctrl_if = ctrl_if_;
    es8311_cfg.gpio_if = gpio_if_;
    es8311_cfg.codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH;
    es8311_cfg.pa_pin = pa_pin;
    es8311_cfg.use_mclk = use_mclk;
    es8311_cfg.hw_gain.pa_voltage = 5.0;
    es8311_cfg.hw_gain.codec_dac_voltage = 3.3;
    es8311_cfg.pa_reverted = pa_inverted_;
    for (int attempt = 0; attempt < ES8311_INIT_RETRY_COUNT && codec_if_ == nullptr; ++attempt) {
        if (attempt > 0) {
            /* 重试前复位总线：首写失败/从机拉低 SDA 时，只重发寄存器写是救不回来的 */
            if (i2c_master_handle != nullptr) {
                i2c_master_bus_reset(static_cast<i2c_master_bus_handle_t>(i2c_master_handle));
            }
            vTaskDelay(pdMS_TO_TICKS(ES8311_INIT_RETRY_GAP_MS));
        }
        codec_if_ = es8311_codec_new(&es8311_cfg);
        if (codec_if_ == nullptr) {
            ESP_LOGW(TAG, "es8311_codec_new failed (%d/%d)", attempt + 1, ES8311_INIT_RETRY_COUNT);
        }
    }

    if (codec_if_ == nullptr) {
        ESP_LOGE(TAG, "Failed to create Es8311AudioCodec after %d attempts", ES8311_INIT_RETRY_COUNT);
    } else {
        ESP_LOGI(TAG, "Es8311AudioCodec initialized");
    }
}

Es8311AudioCodec::~Es8311AudioCodec() {
    esp_codec_dev_delete(dev_);

    audio_codec_delete_codec_if(codec_if_);
    audio_codec_delete_ctrl_if(ctrl_if_);
    audio_codec_delete_gpio_if(gpio_if_);
    audio_codec_delete_data_if(data_if_);
}

void Es8311AudioCodec::UpdateDeviceState() {
    if ((input_enabled_ || output_enabled_) && dev_ == nullptr) {
        esp_codec_dev_cfg_t dev_cfg = {
            .dev_type = ESP_CODEC_DEV_TYPE_IN_OUT,
            .codec_if = codec_if_,
            .data_if = data_if_,
        };
        dev_ = esp_codec_dev_new(&dev_cfg);
        assert(dev_ != NULL);

        esp_codec_dev_sample_info_t fs = {
            .bits_per_sample = 16,
            .channel = 1,
            .channel_mask = 0,
            .sample_rate = (uint32_t)input_sample_rate_,
            .mclk_multiple = 0,
        };
        int err = esp_codec_dev_open(dev_, &fs);
        if (err != ESP_CODEC_DEV_OK) {
            /* 打开失败不要 ESP_ERROR_CHECK（会 panic 重启）：释放本次 dev，下次使能重建自愈 */
            ESP_LOGE(TAG, "esp_codec_dev_open failed: %d, retry on next enable", err);
            esp_codec_dev_delete(dev_);
            dev_ = nullptr;
            return;
        }
        ESP_ERROR_CHECK(esp_codec_dev_set_in_gain(dev_, input_gain_));
        ESP_ERROR_CHECK(esp_codec_dev_set_out_vol(dev_, output_volume_));
    } else if (!input_enabled_ && !output_enabled_ && dev_ != nullptr) {
        esp_codec_dev_close(dev_);
        dev_ = nullptr;
    }
    if (pa_pin_ != GPIO_NUM_NC) {
        int level = output_enabled_ ? 1 : 0;
        gpio_set_level(pa_pin_, pa_inverted_ ? !level : level);
    }
}

void Es8311AudioCodec::CreateDuplexChannels(gpio_num_t mclk, gpio_num_t bclk, gpio_num_t ws, gpio_num_t dout, gpio_num_t din) {
    assert(input_sample_rate_ == output_sample_rate_);

    i2s_chan_config_t chan_cfg = {
        .id = I2S_NUM_0,
        .role = I2S_ROLE_MASTER,
        .dma_desc_num = AUDIO_CODEC_DMA_DESC_NUM,
        .dma_frame_num = AUDIO_CODEC_DMA_FRAME_NUM,
        .auto_clear_after_cb = true,
        .auto_clear_before_cb = false,
        .intr_priority = 0,
    };
    ESP_ERROR_CHECK(i2s_new_channel(&chan_cfg, &tx_handle_, &rx_handle_));

    i2s_std_config_t std_cfg = {
        .clk_cfg = {
            .sample_rate_hz = (uint32_t)output_sample_rate_,
            .clk_src = I2S_CLK_SRC_DEFAULT,
            .mclk_multiple = I2S_MCLK_MULTIPLE_256,
			#ifdef   I2S_HW_VERSION_2    
				.ext_clk_freq_hz = 0,
			#endif
        },
        .slot_cfg = {
            .data_bit_width = I2S_DATA_BIT_WIDTH_16BIT,
            .slot_bit_width = I2S_SLOT_BIT_WIDTH_AUTO,
            .slot_mode = I2S_SLOT_MODE_STEREO,
            .slot_mask = I2S_STD_SLOT_BOTH,
            .ws_width = I2S_DATA_BIT_WIDTH_16BIT,
            .ws_pol = false,
            .bit_shift = true,
            #ifdef   I2S_HW_VERSION_2   
                .left_align = true,
                .big_endian = false,
                .bit_order_lsb = false
            #endif
        },
        .gpio_cfg = {
            .mclk = mclk,
            .bclk = bclk,
            .ws = ws,
            .dout = dout,
            .din = din,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false
            }
        }
    };

    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle_, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle_, &std_cfg));
    ESP_ERROR_CHECK(i2s_channel_enable(tx_handle_));
    ESP_ERROR_CHECK(i2s_channel_enable(rx_handle_));
    ESP_LOGI(TAG, "Duplex channels created");
}

void Es8311AudioCodec::SetOutputVolume(int volume) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    if (dev_ != nullptr) {
        ESP_ERROR_CHECK(esp_codec_dev_set_out_vol(dev_, volume));
    }
    AudioCodec::SetOutputVolume(volume);
}

void Es8311AudioCodec::EnableInput(bool enable) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    if (codec_if_ == nullptr) {
        /* 只报一次：输入任务会 10ms 调一次，避免刷屏；也不能静默，否则表现为“喊不醒且无报错” */
        static bool logged = false;
        if (!logged) {
            logged = true;
            ESP_LOGE(TAG, "codec not initialized, mic unavailable (see es8311_codec_new errors)");
        }
        return;
    }
    if (enable == input_enabled_) {
        return;
    }
    AudioCodec::EnableInput(enable);
    UpdateDeviceState();
    /* 现场定位“麦克风全 0”：首次开麦后打印关键寄存器（此时 start 已跑过） */
    if (enable && !input_dump_logged_ && ctrl_if_ != nullptr && ctrl_if_->read_reg != nullptr) {
        input_dump_logged_ = true;
        auto rd = [this](int reg) {
            int v = 0;
            if (ctrl_if_->read_reg(ctrl_if_, reg, 1, &v, 1) != 0) {
                return 0xFF;
            }
            return v & 0xFF;
        };
        ESP_LOGI(TAG, "es8311 regs: 00=%02x 0d=%02x 0e=%02x 0f=%02x 12=%02x 13=%02x 14=%02x "
                      "15=%02x 16=%02x 17=%02x 18=%02x 19=%02x 1a=%02x 1b=%02x 1c=%02x",
                 rd(0x00), rd(0x0D), rd(0x0E), rd(0x0F), rd(0x12), rd(0x13), rd(0x14),
                 rd(0x15), rd(0x16), rd(0x17), rd(0x18), rd(0x19), rd(0x1A), rd(0x1B), rd(0x1C));
    }
}

void Es8311AudioCodec::EnableOutput(bool enable) {
    std::lock_guard<std::mutex> lock(data_if_mutex_);
    if (codec_if_ == nullptr) {
        static bool logged = false;
        if (!logged) {
            logged = true;
            ESP_LOGE(TAG, "codec not initialized, speaker unavailable (see es8311_codec_new errors)");
        }
        return;
    }
    if (enable == output_enabled_) {
        return;
    }
    AudioCodec::EnableOutput(enable);
    UpdateDeviceState();
}

int Es8311AudioCodec::Read(int16_t* dest, int samples) {
    if (input_enabled_) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_codec_dev_read(dev_, (void*)dest, samples * sizeof(int16_t)));
    }
    return samples;
}

int Es8311AudioCodec::Write(const int16_t* data, int samples) {
    if (output_enabled_) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_codec_dev_write(dev_, (void*)data, samples * sizeof(int16_t)));
    }
    return samples;
}