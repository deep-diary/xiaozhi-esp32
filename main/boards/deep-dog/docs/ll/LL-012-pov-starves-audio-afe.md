# LL-012 POV 忙等任务优先级高于 audio_afe，导致语音唤醒失效

## 现象

- 摇摇棒固件（POV 剖面）烧录后，功能/WS-MCP 正常，但**说唤醒词无反应**。
- 串口启动日志里 AFE/唤醒词初始化都正常：
  - `MODEL_LOADER: Successfully load srmodels`
  - `AfeAudioEngine: Model 0: wn9_nihaoxiaozhi_tts`
  - `AFE Pipeline: [input] -> |VAD| -> |WakeNet(...)| -> [output]`
  - `AfeAudioEngine: Initialized FD AFE ...`
- `self.board.diagnostics` 里 `audio_afe` 优先级 3，`pov_scan` 优先级 5，`pov_scan` 长期 `state=ready`。

## 根因

POV 扫描任务用 `esp_rom_delay_us` 忙等（列间隔 4ms、刷新 ~2.2ms），且优先级 **5** 高于
`audio_afe` 的 **3**。两者都可能落在 core 1：AFE 只有等 POV 进入 RMT 刷新阻塞时才能抢到 CPU，
实时性不够 → WakeNet 漏检。不是内存问题（内部 free ≈32KB、AFE 已成功初始化）。

## 正确做法

- POV 扫描任务优先级必须 **低于** `audio_afe(3)`：默认 `DEEP_DOG_POV_TASK_PRIO=2`。
- 音频优先于画面：POV 被音频抢占后按 `next_us = now` 顺延补列（不补帧），画面偶有轻微抖动可接受。
- 若后续要提升 POV 实时性，优先减小忙等占比（提高列间隔/降低刷新开销），不要抬高优先级。

## 相关文件

- `main/boards/deep-dog/pov/pov_config.h`（`DEEP_DOG_POV_TASK_PRIO`）
- `main/boards/deep-dog/pov/pov_engine.cc`（`TaskLoop`）
- `main/audio/audio_service.cc` / `main/audio/engines/afe_audio_engine.cc`（audio_afe 优先级 3）
