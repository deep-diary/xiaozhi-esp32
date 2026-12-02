# audio · 音频链路（板级）

> 录制 / 播放链路（ES8311 + I2S + `AudioService`）的**板级健壮性**需求。
> 音频引擎与算法（AFE / WakeNet）在上游 `main/audio/`，此处只描述 deep-dog 关心的问题与验收。

| 编号 | 主题 | 状态 |
|------|------|------|
| [A01](./A01-audio-codec-init-robustness.md) | ES8311 初始化健壮性（重试 / 自愈 / 失败可见） | 本轮实施 |

## 相关

- 识音亮灯（消费麦克风电平）：[POV-07](../pov/POV-07-sound-and-ambient.md) · [POV-09](../pov/POV-09-defaults-sound-and-show.md)
- 经验：[LL-014](../../ll/LL-014-es8311-one-shot-init.md)
- 实现：`main/audio/codecs/es8311_audio_codec.cc` · `main/boards/deep-dog/esp_sparkbot_board.cc`
