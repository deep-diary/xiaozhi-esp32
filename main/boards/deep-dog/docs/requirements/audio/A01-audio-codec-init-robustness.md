# A01 · 音频 codec 初始化健壮性（ES8311 重试 / 自愈 / 失败可见）

| 项 | 内容 |
|----|------|
| 路线图 ID | A01 |
| 状态 | 本轮实施 |
| 依赖 | [POV-07](../pov/POV-07-sound-and-ambient.md) · `main/audio/codecs/es8311_audio_codec.cc` · `managed_components/espressif__esp_codec_dev` |

> 目标：消除「烧录 / 软复位后偶发**喊不醒**，再重启一次就正常」这一间歇故障。
> 现场信息：正常下载后无法唤醒，重启（或断电）后可正常识音；怀疑音频芯片驱动 / I2C。

## 1. 现象与对比结论

同一份硬件（ESP32-S3 + ES8311 + OV3660），deep-dog 与官方 `esp-sparkbot` 的**音频链路参数完全一致**
（I2C SDA4/SCL5、MCLK45/WS41/BCLK39/DIN40/DOUT42、16 kHz、`input_gain=30`、`pa_voltage=5.0`、`dac=3.3`、`use_mclk=true`），
差异只在**初始化容错**与**前置负载**：

| 项 | deep-dog | 官方 esp-sparkbot |
|----|----------|-------------------|
| `InitializeI2c` | `i2c_new_master_bus` + `i2c_bus_create` 包装（v2 直接复用已建总线，无副作用） | 仅 `i2c_new_master_bus` |
| 音频 PA | 传 `GPIO_NUM_NC`（46 与背光 PWM 冲突），并重写 `EnableOutput` 不关断 | 传 `GPIO46`，同样重写 `EnableOutput` |
| codec 之前已占 I2C0 的模块 | 摄像头 SCCB（200ms 延时 + 2 次重试）· 触摸 · POV · codec ctor 内 NVS 写 | 仅摄像头 |
| codec 创建失败处理 | `es8311_codec_new` 返回 NULL → 本次开机**永久静音**（只打一条 log） | 同（同样无重试） |

**故障链**（已由代码确认，待一次失败启动的串口日志坐实）：

1. `es8311_open()` 有 ~40 次写 + 3 次读，**任一次失败** → `es8311_codec_new()` 直接 `free` 返回 `NULL`；
   上游 `es8311.c` 自己注释也承认「复位后第一次 I2C 写偶发失败」（目前只对 `GPIO_REG44` 补写一次）。
2. `Es8311AudioCodec` 构造函数失败后只打 `Failed to create Es8311AudioCodec`，`codec_if_` 永久为 `nullptr`。
3. `EnableInput()` 在 `codec_if_==nullptr` 时**静默 return**；`Read()` 无论是否真读到都 `return samples`，
   上层 `InputData` 恒为 true → 输入任务以为「麦克风在正常出流」，AFE 一直吃静音 → **唤醒词永不触发**，
   但屏幕 / WiFi / MQTT / POV 全部正常（用户观感 = “连得上、就是喊不醒”）。
4. ES8311 与摄像头**都没有硬复位脚**（`PWDN/RESET = NC`），MCU 软复位不会复位它们，只有断电才是真复位；
   与本仓库既有记录（[FINDINGS F-09](../catalog/FINDINGS.md) 摄像头“软复位无效、必须 power cycle”）同型。

## 2. 方案（最小加固）

| # | 改动 | 位置 |
|---|------|------|
| 1 | `es8311_codec_new` 失败**重试**（默认 4 次、间隔 50ms）；每次重试前 `i2c_master_bus_reset()` 释放被拉低的 SDA/SCL；每次失败 `ESP_LOGW` | `main/audio/codecs/es8311_audio_codec.cc` |
| 2 | `esp_codec_dev_open` 失败**不再 `ESP_ERROR_CHECK` panic**：记录错误 → `esp_codec_dev_delete` + `dev_=nullptr`，下次使能时重建（自愈） | 同上 |
| 3 | `codec_if_==nullptr` 时 `EnableInput/EnableOutput` 打**一次性 ERROR**（限流），不再静默 | 同上 |
| 4 | 首次开麦后打印一次 ES8311 关键寄存器（`es8311 regs: 00=… 1c=…`），便于现场区分“配置错”与“模拟静音” | 同上 |

不改：引脚 / 采样率 / 增益 / PA 语义 / AFE 优先级 / POV 时序；成功路径行为与官方一致。

参数（可编译期覆盖）：

| 宏 | 默认 | 说明 |
|----|------|------|
| `ES8311_INIT_RETRY_COUNT` | 4 | `es8311_codec_new` 最大尝试次数（含首次） |
| `ES8311_INIT_RETRY_GAP_MS` | 50 | 两次尝试之间延时（ms） |

## 2.1 追加实测：另一类“麦克风全 0”不是初始化能修的

现场复现（2026-12-02，同一块板）：

| 操作 | 扬声器 | 麦克风（`sound_level/sound_lit`） | 唤醒 |
|------|--------|----------------------------------|------|
| 拔插 USB（真正断电）后启动 | 正常 | 正常（`sound_lit` 可到 64） | ✅ `Wake word detected: 你好小智` |
| 仅 MCU 复位（esptool hard reset / 烧录复位）后启动 | 正常 | **恒 0** | ❌ |
| 仅 MCU 复位 + 寄存器级掉电复位（写 `REG00=0x00` 200ms → `0x1F` → 重 init） | 正常 | **仍恒 0** | ❌ |

同一次“麦克风全 0”启动里，寄存器读数完全正常：
`00=80 0d=01 0e=02 0f=00 12=00 13=10 14=1a 15=40 16=05 17=bf 18=00 19=00 1a=00 1b=0a 1c=6a`
（ADC 已上电、模拟 MIC、30dB、0dB、ALC 关）。

**结论**：这类“复位后失聪”发生在**模拟域/硬件侧**，寄存器级复位无效，只有真正断电才能恢复；
固件侧保留寄存器打印用于定位，不做无效的软复位。若需固件可控，硬件上给 ES8311 增加可控电源/复位脚
（或 GPIO 控制其供电）是唯一可靠方案。

## 3. 验收

- [ ] 正常启动日志出现 `Es8311AudioCodec initialized`，无 `Failed to create Es8311AudioCodec`
- [ ] 连续烧录 10 次（每次都直接说话）均能唤醒；如某次 codec 真失败，串口必须有
      `codec init failed after N attempts`，且设备**不死机**（WS-MCP 仍可用）
- [ ] 失败日志可定位：`I2C_If: Fail to write/read to dev 18`、`ES8311: Open fail`、`Adev_Codec: Codec is not open yet`
- [ ] 识音模式（[POV-07](../pov/POV-07-sound-and-ambient.md)）电平随说话上升，不出现“永远 0 却无报错”
- [ ] 出现“麦克风全 0”时，串口 `es8311 regs` 行可用于区分：寄存器正常 = 模拟/硬件；寄存器异常 = 配置问题

## 4. 依赖与挂接

- 经验沉淀：[LL-014](../../ll/LL-014-es8311-one-shot-init.md)
- 索引：[audio/README](./README.md) · [ROADMAP](../ROADMAP.md) · [requirements/README](../README.md)
