# LL-014 ES8311 只在构造时 open 一次：一次 I2C 失败就整机“喊不醒”，只能复位恢复

## 现象

- 烧录（或软复位）后偶发**说唤醒词无反应**；再重启一次 / 断电重上电即恢复。
- 串口其余一切正常（WiFi/MQTT/WS-MCP/POV），**没有 panic**；很容易被误判成“POV 抢 CPU”或“麦克风坏了”。
- 若在失败那次开机抓串口，可见其中一条：
  - `I2C_If: Fail to write to dev 18` / `Fail to read from dev 18`
  - `ES8311: Open fail`
  - `Es8311AudioCodec: Failed to create Es8311AudioCodec`
  - `Adev_Codec: Codec is not open yet`

## 根因

- `es8311_open()`（约 40 次写 + 3 次读）**任一次失败** → `es8311_codec_new()` 直接 `free` 返回 `NULL`；
  上游只对 `GPIO_REG44` 补了第二次写，其余全无重试（`es8311.c` 注释自述“首次 I2C 写偶发失败”）。
- `Es8311AudioCodec` 拿不到 `codec_if_` 后**永久放弃**；`EnableInput()` 在 `codec_if_==nullptr` 时静默 `return`，
  而 `Read()` 无论是否真读都 `return samples` → 上层以为“麦克风在正常出流”，AFE 一直吃静音 → 唤醒词永不触发。
- ES8311 / 摄像头都**没有硬复位脚**（`PWDN/RESET = NC`），MCU 软复位不会复位它们；只有断电才是真复位 → “断电可恢复”。

## 正确做法

1. codec 创建**必须重试**，重试前复位 I2C 总线（SDA 被从机拉低时唯一解）：
   ```cpp
   for (int i = 0; i < ES8311_INIT_RETRY_COUNT; ++i) {
       if (i > 0) { i2c_master_bus_reset(bus); vTaskDelay(pdMS_TO_TICKS(50)); }
       codec_if_ = es8311_codec_new(&cfg);
       if (codec_if_) break;
       ESP_LOGW(TAG, "es8311_codec_new failed (%d/%d)", i + 1, ES8311_INIT_RETRY_COUNT);
   }
   ```
2. `esp_codec_dev_open` 失败不要 `ESP_ERROR_CHECK`（会 panic）：记录 + 释放 `dev_`，下次使能时重建。
3. `codec_if_==nullptr` 时 `EnableInput/EnableOutput` 要打 **ERROR**，不要静默。
4. 排查此类“无声但一切正常”的问题，先看 codec 是否创建成功，再看电平；不要先怀疑任务优先级。

> 注：本板 POV 忙等抢 CPU 是另一个坑，见 [LL-012](./LL-012-pov-starves-audio-afe.md)；两者表象相同、根因不同。

## 追加（2026-12-02）：“麦克风全 0”还有第二类，且软件修不了

- **现象**：扬声器/TTS 正常，`sound_level/sound_lit` 恒 0、喊不醒；**拔插 USB 断电**后立刻恢复（可到 64）。
  只有 **MCU 复位**（烧录 / esptool hard reset）才复发。
- **证据**：失聪那次启动里，首开麦克风后打印的寄存器完全正常：
  `00=80 0d=01 0e=02 0f=00 12=00 13=10 14=1a 15=40 16=05 17=bf 18=00 19=00 1a=00 1b=0a 1c=6a`
  （ADC 上电、模拟 MIC、30dB、0dB、ALC 关）；且试过 `REG00=0x00` 保持 200ms → `0x1F` → 重 init，**仍恒 0**。
- **根因**：不是配置，也不是 `es8311_codec_new` 失败；是 ES8311 模拟域跨 MCU 复位后的锁死状态（或麦克风
  偏置/FPC 接触问题），寄存器级复位无法清除，只有真正断电才恢复。
- **正确做法**：
  1. 这类问题先看串口 `es8311 regs:`：寄存器正常 → 别再改驱动参数，直接排查模拟/硬件；
  2. 现场快速恢复：拔插 USB（真正断电），不是复位/重新下载；
  3. 要固件可自愈，必须**硬件上给 ES8311 可控电源或复位脚**（启动时拉一次），否则软件无解。

## 相关文件

- `main/audio/codecs/es8311_audio_codec.cc`
- `managed_components/espressif__esp_codec_dev/device/es8311/es8311.c`
- `managed_components/espressif__esp_codec_dev/esp_codec_dev.c`
- 需求：[`requirements/audio/A01`](../requirements/audio/A01-audio-codec-init-robustness.md)
