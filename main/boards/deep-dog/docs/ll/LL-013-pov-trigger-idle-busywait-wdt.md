# LL-013 POV 触发模式空闲忙等，饿死 IDLE1 触发 Task WDT

## 现象

- 开启挥动触发同步后烧录运行，约 40s 后串口出现：
  ```
  E task_wdt: Task watchdog got triggered. - IDLE1 (CPU 1)
  E task_wdt: CPU 1: pov_scan
  --- 0x40041a73: ets_delay_us in ROM
  --- 0x4203ae6b: PovEngine::TaskLoop() at pov_engine.cc:297
  ```
- 画面/工具本身无异常，只是周期性 WDT 报错。

## 根因

触发模式下把主循环节奏改成 `pace_ms = min(interval_ms, 2)`（2ms），但等待逻辑只在
`wait > 12000us` 时才 `vTaskDelay`，2ms 的等待永远走 `esp_rom_delay_us()` **忙等**。
`pov_scan`（优先级 2）在静止等待换向时高频空转，core 1 的 `IDLE1`（优先级 0）长期得不到
调度 → Task WDT（默认 5s 未喂）。

## 正确做法

- 触发模式的主循环节奏不要用「2ms 忙等」，按状态分开：
  - **静止等换向**（`!scanning_`）：`vTaskDelay(1)` 阻塞让出 CPU；10ms 轮询与 IMU 100Hz 采样同量级，检测延迟可接受。
  - **正在出列**（`scanning_`）：对 `scan_next_us_` 精确等待，`wait>12ms` 用 `vTaskDelay(wait-4ms)`，否则短忙等。
- 触发路径外的自由扫描保持 `next_us += interval_ms` 的原有节奏。
- 经验：任何「空闲高频轮询」都不能纯忙等，必须周期性 `vTaskDelay` 让出 IDLE。

## 相关文件

- `main/boards/deep-dog/pov/pov_engine.cc`（`TaskLoop` 的等待/节奏分支、`PollTriggerLocked`）
- `main/boards/deep-dog/pov/pov_config.h`（`DEEP_DOG_POV_TASK_PRIO=2`、`DEEP_DOG_POV_TRIGGER_*`）
- `docs/requirements/pov/POV-02-render-modes.md`（挥动触发同步约束）
