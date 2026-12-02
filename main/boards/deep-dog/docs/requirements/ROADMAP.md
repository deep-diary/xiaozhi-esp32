# deep-dog 可追溯路线图

> 权威交付顺序。需求正文在 `dog/`、`vision/`、`mqtt/`、`input/`、`motor/`；本文件只维护**序号、依赖、状态、验收指针**。  
> 板型定位：**可裁剪全功能模块板**（狗控可选，见 [mqtt/M01](./mqtt/M01-board-mqtt-protocol.md)）。

## 交付顺序（拍板）

1. **设备 = HTTP 服务器**：遥控 → MJPEG → 人脸框 → **本地数字 ID** → Immich 真名  
2. **设备 = 流媒体客户端**：MediaMTX 推流，**复用**同一套 `face_ai`  
3. **板级 MQTT 契约（M01）** → 模块文档落地（stream=V-C03 等）  
4. 产品化：Kiosk / 对话个性化  

不并行把 Immich 与推流和本地 ID 绑死；视觉轨当前切片为 **V-C02**（设备推 MediaMTX，人脸永驻）。

## 总表

| 序号 | ID | 文档 | 依赖 | 状态 |
|------|-----|------|------|------|
| D1～D5 | dog 历史 | [dog/DEVELOPMENT_PLAN.md](./dog/DEVELOPMENT_PLAN.md) | — | ✅ 主体完成 |
| D6 | 力矩保护 | 同上 §阶段六 | D1～D5 | 待办 |
| D7 | 大步插值/运控 | 同上 §阶段七 | D3 | 部分进行中 |
| D8 | 晃身/横移 | 同上 §阶段八 | D5 | ✅ |
| D9 | IMU（BMI270） | 同上 §阶段九；MQTT `status/imu` | — | 待办（型号已拍板） |
| D11～D13 | RK3588 / ROS | 同上 | — | 远期 |
| **V-S01** | HTTP 狗控 | [vision/server/S01](./vision/server/S01-http-dog-motion.md) | DogControl | 主体 ✅ |
| **V-S02** | HTTP MJPEG | [vision/server/S02](./vision/server/S02-http-mjpeg.md) | S01 | ✅ |
| **V-S03** | 人脸框叠加 | [vision/server/S03](./vision/server/S03-http-face-overlay.md) | S02 | 一期 ✅ |
| **V-S04** | 本地数字 ID | [vision/server/S04](./vision/server/S04-local-face-numeric-id.md) | S03 | ✅ |
| **V-S05** | Immich 真名 | [vision/server/S05](./vision/server/S05-immich-real-name.md) | S04 | ✅ |
| **V-S06** | 预览/检测 VGA（640×480） | [vision/server/S06](./vision/server/S06-higher-resolution.md) | S02/S05 | §9 代码保留；**联调默认 240²**（8MB PSRAM 并发不足） |
| **V-S07** | 人脸 MCP + registry | [vision/server/S07](./vision/server/S07-face-control-mcp.md) | S05 · M01 | 本轮 |
| **V-S08** | RTSP+人脸 WDT 缓解 | [vision/server/S08](./vision/server/S08-rtsp-face-wdt-mitigation.md) | C02 · S04 | 已落地间隔下限 |
| **V-S09** | Internal SRAM 优化 | [vision/server/S09](./vision/server/S09-internal-sram-optimization.md) | S04/S05 · S08 · M01 status/device | **评估 ✅**（MEM-01～11 待 Agent 逐项落地） |
| V-C01 | MediaMTX 验收 | [vision/client/C01](./vision/client/C01-stream-server-verify.md) | [infra](./vision/infra.md) | 基建可达；完整推拉待稳定 LAN 复验 |
| V-C02 | 设备推流 | [vision/client/C02](./vision/client/C02-device-push-stream.md) | S04/S05、C01 | **固件已实现**（人脸永驻 + MJPEG/RTSP 互斥）；实机长稳待勾 |
| **M01** | 板级 MQTT 总览 | [mqtt/M01](./mqtt/M01-board-mqtt-protocol.md) / [YAML](./mqtt/protocol/deep-dog-mqtt.yml) / [modules](./mqtt/modules/) | infra | **文档 ✅**（入口卡+详情页规格）；**dev 退场 / `device_id` 恒 MAC** 收口 → [00-pairing](./mqtt/modules/00-pairing.md)（对齐云端 REQ-IOT-310） |
| **N01** | SNTP 时钟 | [net/N01](./net/N01-sntp-clock-sync.md) | WiFi | 本轮 |
| **N02** | STA DHCP 寻址 | [net/N02](./net/N02-sta-address.md) | WiFi | **本轮**（默认 DHCP；静态 IP 可选） |
| **N03** | 配网页 MQTT Broker | [net/N03](./net/N03-wifi-portal-mqtt-broker.md) | WiFi AP · M01 | **本轮** |
| V-C03 | MQTT 推流开关 | [mqtt/modules/02-stream](./mqtt/modules/02-stream.md) | C02、**M01** | **固件已实现**（device+stream）；实机 MQTTX 待勾 |
| V-C04 | MQTT 云台 | [mqtt/modules/09-gimbal](./mqtt/modules/09-gimbal.md) | stream 客户端、**M01** | **本轮联调**（固件已有；默认剖面 PWM + GIMBAL；实机 MQTTX 待勾） |
| **I-HANDLE** | 手柄双源输入 | [input/](./input/) · [11-handle](./mqtt/modules/11-handle.md) · [`handle/`](../../handle/) | **M01**；BT 需 Bluepad32+BTstack | **wifi ✅**；BT 适配已落地（默认关）；分区已扩 |
| **I08b** | 通用轴映射 | [input/I08b](./input/I08b-axis-mapping.md) | I08a | 本轮落地 |
| **MOT-01** | CAN 硬件剖面 | [motor/01](./motor/01-can-hw-profile.md) | — | 本轮落地 |
| **MOT-02** | CAN MQTT 透传 | [motor/02](./motor/02-can-mqtt.md) · [12-can](./mqtt/modules/12-can.md) | MOT-01、M01 | 本轮落地 |
| **MOT-03** | 电机 MQTT | [motor/03](./motor/03-motor-mqtt.md) · [14-motor](./mqtt/modules/14-motor.md) | MOT-01、M01 | 本轮落地 |
| **MOT-04/05** | motor catalog + 轴样例 | [motor/04](./motor/04-handle-motor-catalog.md) · [05](./motor/05-analog-axis-sample.md) | I08b、MOT-03 | 本轮落地 |
| **DT-01** | deep-trace 遥测通道 | [mqtt/modules/15-telemetry](./mqtt/modules/15-telemetry.md) | M01 · 云端工位配置 | 本轮落地 |
| **DT-02** | deep-trace HTTP 配对 | [mqtt/modules/16-http-pairing](./mqtt/modules/16-http-pairing.md) · [N03](./net/N03-wifi-portal-mqtt-broker.md) | M01 · 云端 144 | 本轮落地 |
| **CFG-01** | 统一配置中心（设备端） | [config/CFG-01](./config/CFG-01-unified-config-center.md) | DT-02 · N03 | **本轮落地** |
| **CFG-02** | 38/48 引出脚运行时可配置 | [config/CFG-02](./config/CFG-02-ext-pin-runtime-mode.md) | CFG-01 · MOT-01 · M01 | **P1 已落地**（设备端）；后端模板/全模式实机回归待办 |
| **CFG-03** | 编译期联调剖面开关 | [config/CFG-03](./config/CFG-03-compile-time-profiles.md) | CFG-02 · MOT-02 · MOT-03 | **P1 已落地**（默认剖面 = CAN 通讯联调；CAN 收帧与 MOTOR 解耦） |
| **POV-01** | 摇摇棒 v1（单条 64 珠，10 模式 + MCP + 触摸） | [pov/](./pov/README.md) | CIRCULAR_STRIP · SNTP · M01 | **已落地**（编译/烧录/WS-MCP 9 用例 PASS；实物观感待验收） |
| **POV-02** | 摇摇棒双面/双条（GPIO48+38，mirror/dual-layer） | [pov/POV-05](./pov/POV-05-product-roadmap.md) | POV-01 | 待办 |
| **POV-03** | 摇摇棒四条 + IMU 摆动同步 / 128 列 | [pov/POV-05](./pov/POV-05-product-roadmap.md) | POV-02 · D9 | **部分实现**（IMU 摆动方向镜像已落地；摆幅相位同步/128 列远期） |
| **POV-06** | 教学模式：猜单词 + 英文跟读显示（✓/✗ 反馈） | [pov/POV-06](./pov/POV-06-teaching-modes.md) | POV-01 | 本轮实施 |
| **POV-07** | 识音亮灯（音量/音高）+ 氛围灯效（双向流星/星光闪烁） | [pov/POV-07](./pov/POV-07-sound-and-ambient.md) | POV-01 · audio | 本轮实施 |
| **POV-08** | 列时序正弦化 + 亮度上限可调（128 列评估否决） | [pov/POV-08](./pov/POV-08-timing-and-brightness.md) | POV-01 | 本轮实施 |
| **POV-09** | 默认七彩流光 + 音量识音修正 + 上一个模式 + 动感秀（12 效果） | [pov/POV-09](./pov/POV-09-defaults-sound-and-show.md) | POV-01 · POV-07 · audio | 本轮实施 |
| **A01** | 音频 codec 初始化健壮性（ES8311 重试 / 自愈 / 失败可见） | [audio/A01](./audio/A01-audio-codec-init-robustness.md) | POV-07 · `main/audio` | 本轮实施 |
| **DP-00** | 数据点归一化框架 | [docs/interface/04-datapoint-registry](../interface/04-datapoint-registry.md) Phase 0–1 | interop-2 · M01 | 架构就绪，待排期 |
| **DP-01** | 核心模块迁移（device/system/led/servo） | 同上 Phase 2–3 | DP-00 | 待排期 |
| **DP-02** | 全模块迁移 + HTTP/MCP 归一化 | 同上 Phase 4–6 | DP-01 | 待排期 |
| V-P01 | Kiosk / 对话 | [vision/product/P01](./vision/product/P01-kiosk-personalization.md) | S05 | 更后 |

## 依赖关系

```text
S01 → S02 → S03 → S04 → S05 → S06 → C02 → stream(V-C03) → gimbal(V-C04)
                    │                      ↑
                    └── face_ai ───────────┘
C01 ─────────────────────────────────────→ C02
M01 + modules/ ──────────────────────────→ 各模块 MQTT（含 V-C03/C04）
M01 + input/ ────────────────────────────→ I-HANDLE（bt / wifi 双源；固件 planned）
S05 ─────────────────────────────────────→ P01
D9 (BMI270) ─────────────────────────────→ status/imu (modules/03-imu)
M01 + 云端工位配置 ───────────────────────→ telemetry (DT-01)
M01 + 云端 144 ──────────────────────────→ HTTP 配对 (DT-02)
```

## 视觉轨验收速查

| ID | 一句话验收 |
|----|------------|
| S01 | 网页可 init/前进等，不堵 HTTP |
| S02 | 可开关 MJPEG，拉流时仍可遥控 |
| S03 | Streaming + 人脸开 → Canvas 有框 |
| S04 | **不同人显示不同数字 ID**；同人稳定同一 ID；不调 Immich |
| S05 | 本地 ID 可绑定 Immich 真名；失败仍显示数字 ID |
| S06 | 采集 **640×480**（face/Immich）；RTSP **320×240** 推流降级（§9）；Immich crop 短边 ≥320；见 [S06 §9](./vision/server/S06-higher-resolution.md) |
| C02 | 设备推到 MediaMTX，外网/内网可拉；人脸逻辑复用 |

## 基础设施与 MQTT

- 地址：[vision/infra.md](./vision/infra.md)（MediaMTX / EMQX / Immich，无明文密钥）。
- 整板 Topic / 字段：[mqtt/](./mqtt/)（[M01](./mqtt/M01-board-mqtt-protocol.md) + [modules](./mqtt/modules/) 前端详情页规格 + YAML）。

## 功能点与测试

- 全仓库功能点编号（F）/ 测试用例编号（TC）：[catalog/](./catalog/)（规则见 [CONVENTIONS §2.1](../CONVENTIONS.md)）。
- 最近一次全盘自动化测试：[TEST_REPORT.md](./TEST_REPORT.md)；
  失败根因与契约冲突：[catalog/FINDINGS.md](./catalog/FINDINGS.md)。
- 自动化脚本：`scripts/deep_dog/tests/`（`python scripts/deep_dog/tests/run.py`）。
