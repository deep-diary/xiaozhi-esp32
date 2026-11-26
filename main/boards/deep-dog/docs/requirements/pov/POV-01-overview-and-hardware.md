# POV-01 · 摇摇棒总览与硬件

| 项 | 内容 |
|----|------|
| 路线图 ID | POV-01 |
| 状态 | 已落地（实物待验收） |
| 依赖 | 公共 `main/led/circular_strip.*`（WS2812 RMT 驱动）· `net/deep_dog_sntp`（时钟）· `mcp_server` |

## 目标

1. 幼儿园大班教学演示：**点快成线 → 线快成面 → 视觉暂留**，用同一根棒子直观呈现。
2. 9 个演示模式 + 1 个彩球消消乐（详见 [POV-02](./POV-02-render-modes.md)）。
3. 语音 MCP 可切模式、调颜色、调亮度、调列数/列间隔、显示文字/图标/位图、玩消消乐。
4. 断网时可用 3 个触摸键完成核心演示。
5. 结构上为「双面 / 四条灯带」预留扩展，不在第一版写死单条。

## 边界（非目标）

- 第一版实现 **IMU 摆动方向镜像**（避免回程左右镜像）；**双面单棒同画面**已提供（`STRIP1_ENABLE=1`，背面列镜像）；不做 dual-layer 双面内容合成、不做 128 列（列为 POV-05）。
- 第一版**不新增** MQTT topic / 数据点 / deep-trace 前端需求。
- 不改公共 `main/led/` 驱动；不改其它板型。
- 不保证任意大模型都能生成 64×64 位图；内置图标库负责课堂稳定性。

## 硬件

| 项 | 值 |
|----|-----|
| 灯带 | WS2812/GRB，64 珠，160 珠/米（约 40cm） |
| DIN | `DEEP_DOG_POV_STRIP0_GPIO = GPIO48`（`config.h` 可覆盖） |
| 第二面（双面单棒） | `DEEP_DOG_POV_STRIP1_GPIO = GPIO38`，`DEEP_DOG_POV_STRIP1_ENABLE = 0`（默认关；置 1 后同画面、背面列镜像，列间隔自动 ≥6ms） |
| 目标芯片 | ESP32-S3（RMT TX 通道 ≥2，后续双面够用） |
| 与旧灯带关系 | `deep-dog/led/` 设备状态灯在 POV 剖面裁掉（`DEEP_DOG_LED_ENABLE=0`），避免 GPIO/RMT/语义冲突 |

### 坐标与方向

```text
图像坐标（渲染内部）            物理灯带
row 0  ── 远端/棒尖      →     LED0 或 LED63（由 flip_rows 决定）
row 63 ── 握把端
col 0..cols-1 = 挥动扫描的时间列（col 越大越晚亮）
```

- 默认 `flip_rows=true`（`row0=远端/棒尖`，`led = rows-1-row`）；`flip_rows=false` 时 `led = row`（`row0` 落在握把端，点/面会出现在近端）。
- 默认 `flip_cols=false`：按 col 递增扫描；`true` 时反向（用于背面镜像/装反校正）。
- 两个翻转都可 MCP `configure` 或触摸键 3 长按现场调整。

### 供电与信号（强制）

- 64 颗全白峰值 ≈ **3.84A**；**禁止**从板载 5V/USB 取全亮电流。
- 独立 5V/≥4A 电源，与主板**共地**；灯带入口并联 **1000µF** 电解 + 0.1µF。
- DIN 串 **330–470Ω**；3.3V 数据建议经 **74HCT125/74AHCT1G125** 电平转换到 5V。
- 固件侧亮度上限 `DEEP_DOG_POV_BRIGHTNESS_CAP=96`（≈37%），默认等级 **2**（≈12%，适配 Mac USB 供电），模式九默认彩色而非全白。
- 扫描任务优先级 **2**（低于 `audio_afe` 的 3）：避免忙等饿死唤醒词检测；POV 在音频处理后会顺延补列。
- IMU（BMI270）在 WiFi 后就绪并绑定；摆动方向镜像参数 `DEEP_DOG_POV_SWING_*`，可 MCP `set_swing` 现场改轴/反向。

## 编译剖面

`board_features.h` 新增 `DEEP_DOG_PROFILE_POV` 并设为默认：

| 宏 | 值 | 说明 |
|----|----|------|
| `DEEP_DOG_POV_ENABLE` | 1 | 编入 POV 模块 |
| `DEEP_DOG_CAN_ENABLE` / `MOTOR` / `DOG` / `ARM` | 0 | 不占用 38/48 |
| `UART` / `RS485` / `IO` / `AD` / `LED` / `SERVO` / `GIMBAL` | 0 | 同上 |
| `DEEP_DOG_VISION_HUB_ENABLE` / `FACE_AI_ENABLE` | 0 | 省 internal/PSRAM |
| `DEEP_DOG_HANDLE_ENABLE` | 0 | 不启 BT |
| `DEEP_DOG_CAMERA_ENABLE` | 0 | 跳过摄像头初始化（板级新增宏） |
| `DEEP_DOG_WS_MCP_ENABLE` | 1 | 局域网 MCP 调试（8080/ws） |
| `DEEP_DOG_MQTT_ENABLE` / `IMU_ENABLE` | 1 | 保留板级 MQTT 与 IMU（IMU 供后续同步） |

运行时 `ext_pin` **不初始化**（POV 独占 38/48），`EXT_PIN_MODE` 兜底设为 `none`。

> 切回 CAN：把 `board_features.h` 的默认剖面改回 `DEEP_DOG_PROFILE_CAN_COMM` 重编即可。

## 资源预算

| 项 | 估算 |
|----|------|
| 帧缓冲 `frame_[64*64]`（调色板索引） | 4KB BSS |
| 字库（8×16 × ~45 字） | ~0.7KB flash |
| 扫描任务栈 | 5KB |
| 扫描占用 | 每列刷新 ≈1.9ms；4ms 列间隔下约半核（专用核 1） |

## 验收

- [ ] 编译产出 `POV-01` 剖面固件，启动日志 `pov init gpio=48 rows=64 cols=64`
- [ ] 启动无 `ESP_LOGE`、无 WDT/panic，WiFi/语音/MCP 正常
- [ ] `ext_pins skipped (POV)`，CAN 相关日志不出现
- [ ] 实物：挥动可见线/面/文字/时钟/表情/图标，触摸键可用
