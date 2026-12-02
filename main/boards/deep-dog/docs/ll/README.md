# ll — Lessons Learned（经验教训）

本目录用于沉淀 deep-dog 开发/联调中**踩过的坑**，便于后续快速查阅、避免重复踩坑。

## 什么时候记

满足以下**任一条**就应记录（避免把「一眼可见的小笔误」也写进来）：

- 排查耗时较长、结论非显而易见；
- 容易再次复现、且复现成本高（涉及编译/烧录/硬件/环境）；
- 属于「配置 / 环境 / 流程」类问题，而非一次性代码笔误；
- 结论能直接指导「下次该怎么做」——有明确正确做法。

## 怎么记（约定）

1. **命名**：`LL-NNN-<short-slug>.md`，`NNN` 三位序号、全局递增（从 `001` 开始），不复用旧号。
2. **必备结构**（每条坑一小节）：
   - **现象**：看到什么日志 / 报错 / 表现。
   - **根因**：为什么发生（一句话说清）。
   - **正确做法**：可直接照做的命令或改法。
   - **相关文件**：涉及的源码 / 配置路径。
3. **编码**：文件名用 ASCII，正文用中文；命令用代码块。
4. **挂索引**：新增后在本 `README.md` 的「索引」更新一行。
5. **不写敏感信息**：密码、Token、密钥一律不写。

## 模板

```markdown
## LL-NNN 一句话标题

- **现象**：...
- **根因**：...
- **正确做法**：
  ```bash
  ...
  ```
- **相关文件**：`path/to/file`
```

## 索引

| 编号 | 标题 | 关键词 |
|------|------|--------|
| [LL-001](./LL-001-board-config-and-bringup.md) | 板级编译配置与联调踩坑合集 | sdkconfig / config.json / OV3660 / 串口占用 / IDF 环境 / MQTT 默认值 / WinError 32 / ext_pins 模式(PWM/CAN) / DEEP_DOG_*_ENABLE 宏未定义 |
| [LL-002](./LL-002-board-type-not-switched.md) | 板型未切换导致编出别的板 | BOARD_TYPE / sdkconfig / 编错板 / SKU=deep-dog |
| [LL-003](./LL-003-ccache-cmake-cxx-features.md) | ccache 导致 CMake CXX 特性探测失败 + 新增源需 reconfigure | ccache / target_compile_features / GLOB / undefined reference |
| [LL-004](./LL-004-httpd-and-datapoint-http.md) | HTTP/WS 服务与 ESP-IDF httpd 踩坑 | uri_match_fn / 通配符 URI 404 / ESP_ERR_HTTPD_TASK / internal 内存 / 复用 httpd |
| [LL-005](./LL-005-restore-headers-and-union-size-measure.md) | 还原头文件后增量编译不生效 + 全模式固件体积实测方法 | Copy-Item mtime / ninja 假增量 / 全集体积 / nm 符号校验 |
| [LL-006](./LL-006-serial-open-resets-esp32.md) | pyserial 打开 COM6 触发 ESP32 自动复位 | DTR/RTS / EN·GPIO0 / 自动下载电路 / 串口发现 / MQTT retain 发现 |
| [LL-007](./LL-007-ide-edit-timeout-duplicate-write.md) | IDE 编辑工具超时后改动其实已落盘，重试会造成重复写入 | Edit 超时 / IDE Command timeout / redefinition / 重复应用 / 重试前先读 |
| [LL-008](./LL-008-subinstance-cmd-flat-field.md) | 多实例写入 `<sub>_<point>` 与注册表 id `module.<sub>.<point>` 不一致 | 子实例 / has_sub_instances / cmd 扁平字段 / 契约与实现漂移 / 单实例用例掩盖 |
| [LL-009](./LL-009-stack-trim-use-steady-state-hwm.md) | 裁任务栈必须用「稳态」stack_hwm | stack_hwm / 低估 / 栈裁剪 / 串口只打 Top8 / TLS 重连 / diagnostics |
| [LL-010](./LL-010-can-rx-gated-by-motor-enable.md) | CAN 收帧任务被 MOTOR_ENABLE 门控，关电机后「看着还在、实际收不到帧」 | CanRxTask / MOTOR_ENABLE / tunnel 无帧 / Bus-Off 不自愈 / 半条链路 |
| [LL-011](./LL-011-wsmcp-after-activation.md) | WS-MCP 要等激活后启动，且串口一开就复位 | WS-MCP 8080 / post-activation / No route to host / 串口 DTR/RTS / POV 测试 |
| [LL-012](./LL-012-pov-starves-audio-afe.md) | POV 忙等任务优先级高于 audio_afe，导致语音唤醒失效 | POV / 忙等 / 任务优先级 / audio_afe / WakeNet 漏检 |
| [LL-013](./LL-013-pov-trigger-idle-busywait-wdt.md) | POV 触发模式空闲忙等，饿死 IDLE1 触发 Task WDT | task_wdt / IDLE1 / pov_scan / 忙等 / vTaskDelay / 触发同步 |
| [LL-014](./LL-014-es8311-one-shot-init.md) | ES8311 只在构造时 open 一次：一次 I2C 失败就整机“喊不醒”，只能复位恢复 | ES8311 / es8311_codec_new / I2C 首写失败 / 唤醒词 / 静默无声 / 软复位不复位外设 |
| [LL-015](./LL-015-pitch-autocorrelation-minlag-bias.md) | 自相关测音高：静音被锁成 941Hz、真音高偏高 7% | NSDF / 最短 lag / 旁瓣 / 抛物线插值 / 音高 941Hz / 底噪哼声 |
