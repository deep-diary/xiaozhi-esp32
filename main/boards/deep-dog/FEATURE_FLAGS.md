# deep-dog 功能开关与可复用配置

> **与 Deep Thumble（不倒翁）**：多数能力先在本板落地，再按剖面裁剪移植到 [`deep-thumble`](../deep-thumble/)。产品形态与开源板参考见 [`deep-thumble/docs/开源产品板参考-不倒翁.md`](../deep-thumble/docs/开源产品板参考-不倒翁.md)。

同硬件（ESP-SparkBot 系）只改两处即可切换产品形态：

| 文件 | 职责 |
|------|------|
| [`config.h`](./config.h) | 硬件 GPIO + **自由引出脚成对模式** `DEEP_DOG_EXT_PIN_MODE`（CAN 产品链剖面下由剖面顺带派生，见下） |
| [`board_features.h`](./board_features.h) | 顶部 **`DEEP_DOG_PROFILE` 联调剖面**（改这一行）+ 分层 ENABLE：**引出脚外设**（CAN/UART/IO/LED…）→ 产品链 → **与脚位无关** |

**日常最先改的是剖面**（见 [`docs/requirements/config/CFG-03`](./docs/requirements/config/CFG-03-compile-time-profiles.md)）：

| `DEEP_DOG_PROFILE` | CAN | MOTOR | DOG | ARM | 隐含 `EXT_PIN_MODE` | 适用 |
|--------------------|-----|-------|-----|-----|---------------------|------|
| `DEEP_DOG_PROFILE_CAN_COMM`（**默认**） | 1 | 0 | 0 | 0 | `CAN` | CAN 透传/总线联调；**不背电机栈**（省 `DeepMotor` + `can_rx` 4KB 栈） |
| `DEEP_DOG_PROFILE_MOTOR` | 1 | 1 | 0 | 0 | `CAN` | 单电机调试 |
| `DEEP_DOG_PROFILE_DOG` | 1 | 1 | 1 | 0 | `CAN` | 四足运控 |
| `DEEP_DOG_PROFILE_FULL` | 默认值 | 1 | 0 | 0 | **不干预**（沿用 `config.h`） | 等价于"不设剖面"，按下面 `*_ENABLE` 默认值 |

剖面块只做**预设赋值**，下方 `#ifndef` 默认值与钳位逻辑不变，仍可用 `-DDEEP_DOG_MOTOR_ENABLE=1` 单独覆盖。
剖面还会**顺带定掉编译期兜底引出脚模式**（CFG-03 §3.2）：`board_features.h` 里 `#undef` 后重定义
`DEEP_DOG_EXT_PIN_MODE` / `*_MODE_STR`（因为本文件是 `config.h` 在 mode 与 STR 之后才 include 的），
免去"裁 CAN 却忘了改 `config.h` 默认模式 → 首启 apply 失败回滚 `none`"。要手工指定 mode 就选 `PROFILE_FULL`。

> **CAN 收帧不随 MOTOR 关闭而消失**（CFG-03 §3.3）：`can_rx` 任务的门控已从
> `CAN_ENABLE && MOTOR_ENABLE` 放宽为 `CAN_ENABLE`，无电机时任务参数为 `nullptr`，
> 仅跳过"帧 → 电机状态解算"。`CAN_ENABLE=1` 时 tunnel / `status/can` / Bus-Off 自愈**全部保留**。
> 若用 `PROFILE_FULL` + 手工裁掉 `CAN_ENABLE`，则须自查兜底模式：把 `DEEP_DOG_EXT_PIN_MODE` 设为 `NONE`（否则首启 apply 失败回滚）。

**云台 vs 裸舵机（同脚二选一，编译期）**：`board_features.h` 里的 `DEEP_DOG_GIMBAL_ENABLE`（默认 1，`PWM` 生效模式下初始化云台）。不要单独改底层 `Servo.c` 开关；驱动随 `GIMBAL|SERVO` 自动编入。模块侧请 `#include "config.h"`，**禁止**直接 include `board_features.h`（否则 `*_AVAILABLE` 未定义会被当成 0，误关云台）。

模块参数（波特率、电机增益、步态等）留在各目录 `*_config.h`，**不要**在模块内写死 GPIO 38/48。

## 引出脚成对模式

`DEEP_DOG_EXT_PIN_A_GPIO` / `B` 默认 38 / 48。

| `DEEP_DOG_EXT_PIN_*` | AVAILABLE | 典型用途 |
|---------------------|-----------|----------|
| `NONE` | — | 前端壳联调 |
| `CAN` | `CAN_AVAILABLE` | TWAI；A=TX B=RX |
| `UART` | `UART_AVAILABLE` | A=TXD B=RXD |
| `RS485` | `RS485_AVAILABLE` | 占位 |
| `PWM` | `PWM_AVAILABLE` | 舵机/云台 pan/tilt |
| `IO` | `IO_AVAILABLE` | **纯 GPIO** 输入/输出（A/B 两路；与 LED 互斥） |
| `AD` | `AD_AVAILABLE` | 占位 |
| `LED` | `LED_AVAILABLE` | **WS2812 灯带**；A=DIN，B 空闲；用 `LED_ENABLE`，**不要**开 `IO_ENABLE` |

同一 `EXT_PIN_MODE` 下 **IO 与 LED 不会同时 AVAILABLE**；灯带不是「IO 的一种用法」，而是独立模式。

> **运行时可配置（已落地，CFG-02）**：38/48 模式不再需要重编固件——所有引出脚软件栈全部编入，
> 由 NVS / 配置中心下发 `io.ext_pins.mode` 决定生效模式（**重启生效**，失败自动回滚）。
> `DEEP_DOG_EXT_PIN_MODE` 现在只是**编译期默认/兜底**。详见 [`swrs/config/CFG-02`](./docs/requirements/config/CFG-02-ext-pin-runtime-mode.md)。

## 引出脚外设 ENABLE（`board_features.h`，默认全 1 = 编入）

| 宏 | 生效模式 | 说明 |
|----|----------|------|
| `CAN_ENABLE` / `MOTOR_ENABLE` | `can` | TWAI + DeepMotor（运行时按模式初始化） |
| `UART_ENABLE` | `uart` | 串口 echo |
| `RS485_ENABLE` | `rs485` | 占位 |
| `IO_ENABLE` | `io` | 普通 GPIO 栈（`io_ext/`） |
| `AD_ENABLE` | `ad` | 占位 |
| `LED_ENABLE` | `led` | WS2812 + MQTT/MCP（`led/`）；DIN 默认 38，可在 `config.h` 覆盖 `DEEP_DOG_LED_STRIP_GPIO` |
| `SERVO_ENABLE` / `GIMBAL_ENABLE` | `pwm` | 舵机 / 云台（同脚互斥，`GIMBAL` 优先） |

> CFG-02 后：`*_ENABLE=1` 只表示「编入固件」，**不再要求**与 `EXT_PIN_MODE` 匹配；
> 真正决定初始化哪个栈的是运行时生效模式（`ext_pin/`）。
> 反过来，把某栈 `*_ENABLE` 改回 `0` 仍可裁剪省 flash —— 该模式会自动从
> `device/info.ext_pins.supported_modes` 白名单消失（前端随之禁用、下发返回 `E_UNSUPPORTED_MODE`），
> 所以裁剪只需改 `board_features.h` 一处（白名单是条件编译的）。

**灯带不在 38/48 上时**：在 `config.h` 里 `#define DEEP_DOG_LED_STRIP_GPIO GPIO_NUM_xx` 即可；仍用 `LED_ENABLE=1`，**不要**改用 `IO_ENABLE`。

## 摇摇棒（POV）

- 编译剖面 `DEEP_DOG_PROFILE_POV`（**默认**）：`DEEP_DOG_POV_ENABLE=1`，38/48 归 POV，`ext_pin` **不初始化**。
- GPIO：`DEEP_DOG_POV_STRIP0_GPIO=48` / `STRIP0_COUNT=64`；背面 `DEEP_DOG_POV_STRIP1_GPIO=38`（`STRIP1_ENABLE=0` 默认关；置 1 为双面单棒同画面，背面 `STRIP1_MIRROR_COLS=1` 列镜像，列间隔自动 ≥6ms）。
- 参数见 [`pov/pov_config.h`](./pov/pov_config.h)：列数/列间隔/亮度上限/字库行偏移/游戏参数。
- 亮度：默认等级 **2**、上限 96（适配 Mac USB 供电）；语音/MCP 可调。
- IMU：默认 auto 轴、25dps 阈值，按角速度符号翻转列顺序（`set_swing` 可改轴/反向）；扫描任务优先级 2（低于 audio_afe 3，避免饿死唤醒词）。
- 挥动触发同步（默认开）：gyro 换向（≥35dps、80ms 去抖）才从第 0 列画一帧；静止时挥动类模式熄灭；`set_trigger` 可现场开关/调轴/调阈值。
- 列时序（POV-08）：默认按**正弦（acos）模板**分配每列时长，且**只做轻微差异**（权重夹在平均列间隔的 80%–125%，绝对 1.5–30ms），避免端列被拉宽/中间被压短；`set_trigger(profile=0)` 退回均匀时序。
- 亮度上限（POV-08）：`set_style(cap=8..255)`，默认 **96**（USB 安全），接锂电池可语音调到 160/200；**不持久化**，重启回 96。实际亮度=`level×cap/8`。
- **128 列不实现**：单列刷新 2.2ms 导致无时间余量，且 64 列弧长已≈1 灯珠间距（评估见 POV-08）。
- 模式（教学→娱乐）：`dot/surface/text/clock/words/speak/face/image/sound/flow/sparkle/breathe/marquee/solid/game/show`，`next_mode` / `prev_mode` 或触摸键 1 顺次切换。
- 默认七彩流光（POV-09）：默认 `color_mode=rainbow`；图标/表情/消消乐球/判分 ✓✗ 保留功能色；`set_style(color_name=红/…/彩虹)` 可改。
- 识音亮灯（POV-07）：默认 **音量**（`source=0`）；`sound` 模式开启空闲输入监听（不依赖唤醒词/AFE），600ms 无新电平即衰减熄灭；音高模式按需分配 4KB 采样缓冲。
- 动感秀（POV-09）：模式 16 `show`，6 种自创效果每 5s 轮换（行波/心跳/对撞/旋涡/流星雨/虹彩）；`set_show(effect)` 固定，`-1` 恢复轮换。
- 教学模式（POV-06）：猜单词（30 词库，棒子显示英文、AI 判中文；连错 3 次讲解）、英文跟读分页显示 + ✓/✗ 判分。
- 消消乐：3 色（红/绿/蓝）；速度档每格 6000/2250/1200/800/600ms（默认 2）。
- 默认扬声器音量 **100**（板级 ES8311 构造写入 NVS）。
- 供电：64 珠全白峰值约 **3.84A**，必须独立 5V/≥4A、共地、1000µF、330–470Ω 串阻，建议 74HCT125 电平转换。
- 代码：[`pov/`](./pov/)；需求：[`docs/requirements/pov/`](./docs/requirements/pov/README.md)。

## 分层 ENABLE（CAN 栈）

```text
EXT_PIN=CAN → CAN_AVAILABLE
CAN_ENABLE → MOTOR_ENABLE → DOG_ENABLE
                          ↘ ARM_ENABLE
```

预处理钳位在 `board_features.h`：缺依赖时强制下层为 0。

`leg/`、`trajectory/` 属于四足步态，随 **DOG** 使用；单电机调试不必开 DOG。

板级初始化（`esp_sparkbot_board.cc`）按层调用：`InitializeCan` →（**`CAN_ENABLE=1` 即建**）`can_rx` 收帧任务 +（`MOTOR_ENABLE=1` 时）`DeepMotor` →（可选）`DogControl` / `Arm` 占位。

> 说明：`can/`、`motor/`、`dog/`、`leg/`、`trajectory/` 的实现 TU 用整文件 `#if DEEP_DOG_*_ENABLE` 门控（`WHOLE_ARCHIVE` 下空 TU 几乎不占 flash）。调用侧（板级初始化 / MCP / HTTP 狗 API / 触摸）同步 `#if`。改开关后普通重编即可，无需改 CMake。

## 联调剖面

> CFG-02 后「剖面」= **运行时生效模式**（`ext_pin/` 决定）。下表 `EXT_PIN` 列即目标 mode；
> 产品级开关（`DOG` / `ARM` / `SERVO` vs `GIMBAL`）仍需编译期决定。

| 剖面 | EXT_PIN | CAN | MOTOR | DOG | ARM | SERVO/GIMBAL | 说明 |
|------|---------|-----|-------|-----|-----|--------------|------|
| **CAN 通讯联调（当前默认）** | `CAN` | 1 | **0** | 0 | 0 | 0 | `PROFILE_CAN_COMM`：TWAI + `can_rx` 收帧 + can MQTT 透传/心跳/自愈；**无电机栈**；GPIO38(TX)/48(RX) |
| 单电机 | `CAN` | 1 | 1 | 0 | 0 | 0 | `PROFILE_MOTOR`：TWAI + DeepMotor + can/motor MQTT + handle motor/轴；GPIO38(TX)/48(RX) |
| 云台 | `PWM` | 0 | 0 | 0 | 0 | 0/1 | 产品 pan/tilt MQTT + 手柄 keymap；GPIO38/48 |
| 舵机调试 | `PWM` | 0 | 0 | 0 | 0 | **1/0** | 2 路裸舵机 MQTT/MCP（与云台互斥） |
| 灯带联调 | `LED` | 0 | 0 | 0 | 0 | 0 | `LED_ENABLE=1`；DIN=`gpio_a`(38) |
| **摇摇棒 POV** | `NONE` | 0 | 0 | 0 | 0 | 0 | `PROFILE_POV`：POV 独占 48(DIN)/38；`POV_ENABLE=1`；不初始化 ext_pin |
| 前端壳 | `NONE` | 0 | 0 | 0 | 0 | 0 | MQTT 设备页联调 |
| 瘦剖面 | `LED` | 0 | 0 | 0 | 0 | 0 | **240²** 采集/人脸/RTSP；§9 640 代码保留 |
| 四足狗 | `CAN` | 1 | 1 | 1 | 0 | 0 | 完整运控 |
| 机械臂 | `CAN` | 1 | 1 | 0 | 1 | 0 | 占位，实现后启用 |
| UART | `UART` | 0 | 0 | 0 | 0 | 0 | `UART_ENABLE=1` |

非引脚开关（默认可按联调需要改 `board_features.h` / 各 `*_config.h`）：

- `DEEP_DOG_MQTT_ENABLE`（默认 1）
- `DEEP_DOG_VISION_HUB_ENABLE` / `FACE_AI` / `IMU` / `TRACK_MQTT`
- **`DEEP_DOG_FACE_AI_DEFAULT_ENABLED`**（`face_ai_config.h`，**默认 0**：开机不启检测/识别；`face/cmd` 可再开）
- **`DEEP_DOG_VISION_PUSH_AT_BOOT`**（`vision_config.h`，**默认 0**：不开自动推流）
- `DEEP_DOG_HTTP_SERVER_ENABLE`（默认 0）
- `DEEP_DOG_HANDLE_ENABLE`（云台剖面默认 1；瘦剖面可关）
- **`DEEP_DOG_CAN_HEARTBEAT_MS`**（`can/can_config.h`，**默认 2000**：每 2 s 注入 1 条模拟 RX 心跳帧
  `id=0x1F000000`，仅走 MQTT 透传、**不写总线**，用于区分「透传链路故障」与「总线无报文」；`0` = 关闭）
- **`DEEP_DOG_CAN_HEALTH_CHECK_MS`**（`can/can_config.h`，**默认 1000**：轮询 TWAI 状态，
  Bus-Off 自动 `recover()` + `restart()`；次数上报 `status/can.bus_off_count` / `recover_count`）
- **`DEEP_DOG_CAN_TX_TEST_MS`**（`can/can_config.h`，**默认 1000**：每 1s **真正往总线写**一条
  `DEEP_DOG_CAN_TX_TEST_ID`（默认 `0x1F000002`，扩展帧）的周期帧，用于验证对端能否收到；
  `0` = 关闭。⚠️ 总线上无人 ACK 时每次失败都会把 TEC 顶满 → Bus-Off 风暴（现象：本节点一接入
  总线，PCAN 就偶发红闪）。与 MQTT 心跳区别：心跳**不写总线**）
- **`DEEP_DOG_CAN_HEALTH_LOG_MS`**（`can/can_config.h`，**默认 5000**：每 5s 串口打印
  `CAN health: state/rx_fps/rx_total/tx_total/rx_err/tx_err/bus_err/bus_off/recover`，不经 MQTT；
  联调结束可设 `0` 关闭）
- **调试期让内存 + 单模式编译（CFG-03 剖面预设）**：`DEEP_DOG_PROFILE=CAN_COMM` 时自动关掉
  `DEEP_DOG_FACE_AI_ENABLE`（人脸识别，S09/F-10 家族最大 internal 消耗）、并**裁掉 38/48 上其它外设栈**
  （`UART/RS485/IO/AD/LED/SERVO/GIMBAL` = 0），只编 CAN 栈 —— 避免无关外设（引脚重配 / LEDC·RMT /
  常驻任务 / 内存）引入干扰；换外设改剖面重编即可。需要人脸时改剖面或 `-DDEEP_DOG_FACE_AI_ENABLE=1` 覆盖。
  ⚠️ 裁掉后 `device/info.ext_pins.supported_modes` 白名单缩小，前端会相应禁用这些模式。
- **`DEEP_DOG_CAN_LISTEN_ONLY`**（`can/can_config.h`，**默认 0**）：诊断开关，设 1 时控制器进入
  `TWAI_MODE_LISTEN_ONLY` —— **不发 ACK / 不发 error flag，物理上不干扰总线**，用于隔离
  「本节点是否在干扰总线」与「接收链路是否正常」（该模式下写总线一律失败，仅作诊断）。
- CAN 透传默认值：`tunnel=true`、`allow_tx=true`、`ext_only=false`、`max_hz=100`（`mqtt/modules/can_mqtt.h`
  成员初值，**联调剖面**；`allow_tx=true` 表示网页可注入原始帧，`ext_only=false` 表示标准帧也上报，
  量产/正式版本须改回 `allow_tx=false`、`ext_only=true`）

引出脚外设 ENABLE 见上表（`CAN`/`UART`/`IO`/`LED` 等）；**灯带只用 `LED_ENABLE`，不用 `IO_ENABLE`**。

## MQTT 上报

`device/info`（retain）含：

```json
"ext_pins": {
  "mode": "can", "gpio_a": 38, "gpio_b": 48,
  "supported_modes": ["can","pwm","led","uart","rs485","io","ad","none"],
  "pending_mode": "pwm", "apply_policy": "restart"
},
"capabilities": { "can", "motor", "dog", "arm", "uart", "servo", "gimbal", "led", ... }
```

前端：`ext_pins.mode` 选总线类页面；`capabilities.motor` vs `dog` 区分电机调试与四足。编译默认 `config.h` 为 **`EXT_PIN=CAN`**（单电机 CAN 联调，38=TX/48=RX），可运行时改（`pending_mode` → 重启生效）。MQTT 联调默认 broker 见 [infra.md](./docs/requirements/vision/infra.md)（`192.168.3.73:1883（本机 EMQX；见 infra.md）`）。

## 目录与依赖

```text
config.h / board_features.h
    ├─ can/          ← CAN_ENABLE（实现 TU 整文件 #if）
    ├─ motor/        ← MOTOR_ENABLE（整文件 #if）
    ├─ dog/ leg/ trajectory/  ← DOG_ENABLE（整文件 #if）
    ├─ arm/          ← ARM_ENABLE（占位）
    ├─ uart/ rs485/ io_ext/ ad/  ← 对应 EXT 模式（IO=纯 GPIO）
    ├─ servo/ gimbal/ ← PWM 模式
    ├─ led/          ← LED_ENABLE（EXT_PIN=LED；非 IO 栈）
    ├─ mqtt/ vision/ face_ai/ sensor/ http-server/ …
    └─ esp_sparkbot_board.cc 编排
```
