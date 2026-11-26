# 摇摇棒（POV Shake Stick）开发规划

> 目标：在 `main/boards/deep-dog/` 内新增 `pov/` 模块，用 GPIO48 驱动 64 颗 WS2812，基于视觉暂留实现 9 个演示模式 + 1 个彩球消消乐游戏，语音 MCP + 3 个触摸键控制；本轮完成开发、编译、烧录、日志验证，用户做最终实物验收。

***

## 1. 结论与关键决策

| 项    | 决策                                                                                      |
| ---- | --------------------------------------------------------------------------------------- |
| 编译剖面 | 新增 `DEEP_DOG_PROFILE_POV` 并**设为默认**；裁掉 CAN/电机/视觉/人脸/手柄/旧灯带等，GPIO38/48 归 POV 独占          |
| 驱动复用 | 复用公共 `main/led/circular_strip.*`（RMT/WS2812），**不改公共驱动**；每面灯带一个 `CircularStrip` 实例       |
| 扫描方式 | 第一版**固定时间列扫描**（可语音调列间隔），不做 IMU 摆幅同步（列入 P2/P3）                                           |
| 模式六  | 原始 64×64 单色位图（hex 1024 字符）**+ 内置彩色图标库**（花/心/星/太阳/彩虹/鱼/笑脸…）                              |
| 控制入口 | 语音 MCP（12 个 `self.pov.*` 工具）+ 3 个触摸键；**本轮不新增 MQTT 契约**，不做 deep-trace 前端同步               |
| 新增游戏 | 模式十「彩球消消乐」：25 球/局、6 种颜色、5 档速度、胜利自动语音播报                                                  |
| 灯珠方向 | 图像坐标 row0 = 远端（棒尖），row63 = 握把端；`flip_rows/flip_cols` 可现场翻转                              |
| 字库   | `16×8` 按行业惯例解释为 **8 列 × 16 行**（8x16 ASCII 点阵），大写字母 + 0-9 + `:-.`                        |
| 功耗安全 | 64 颗全白峰值约 3.84A；亮度上限 `DEEP_DOG_POV_BRIGHTNESS_CAP=128`（约 50%），默认等级 4（≈25%），文档强制外接 5V 电源 |

***

## 2. 需求文档先行（必须先于代码提交）

按 `.trae/rules/deep-dog-docs-first.md` 与 `docs/CONVENTIONS.md`，先落文档再写实现：

### 2.1 新建需求文档 `main/boards/deep-dog/docs/requirements/pov/`

| 文件                                | 内容                                                  |
| --------------------------------- | --------------------------------------------------- |
| `README.md`                       | 域索引：目标、硬件、10 个模式、MCP/触摸入口、状态表、依赖                    |
| `POV-01-overview-and-hardware.md` | 目标/非目标、物理形态、LED 方向约定、供电与数据线要求、POV 剖面、内存预算           |
| `POV-02-render-modes.md`          | 画布/扫描时序/亮度/颜色/彩虹；模式 1–9 规则；模式 10 消消乐完整规则与状态机        |
| `POV-03-control-mcp.md`           | 12 个 MCP 工具字段表、触摸键映射、`pov_game:` 唤醒播报契约 + 云端 prompt |
| `POV-04-font-icon-bitmap.md`      | 8x16 字库字符集、内置图标清单、64×64 位图 hex 格式与错误码、验证方法          |
| `POV-05-product-roadmap.md`       | 长期产品三步：单条 → 双面/双条/四条 → IMU 摆动同步/128 列；机械、供电、扩展接口    |

### 2.2 同步更新既有索引/规范

* `docs/requirements/README.md`：目录表新增 `pov/`

* `docs/requirements/ROADMAP.md`：新增 `POV-01`（本轮）、`POV-02`、`POV-03` 及依赖

* `docs/requirements/catalog/FEATURES.md`：新增 `pov` 域号段 **F1450–F1499**（约 20 条功能点）

* `docs/requirements/catalog/TESTS.md`：新增对应 `TC1450…`（MCP 自动 + 串口 + 人工观感）

* `docs/CONVENTIONS.md` §2.1 域词表追加 `pov | F1450–F1499`

* `main/boards/deep-dog/FEATURE_FLAGS.md`：新增 POV 剖面行、宏表、供电说明

* `main/boards/deep-dog/README.md`：目录结构 + POV 简介

* 新建 `main/boards/deep-dog/pov/README.md`：模块职责/分层/对外接口/需求出处

***

## 3. 现状分析（已核对）

* **驱动**：`main/led/circular_strip.{h,cc}` 提供 `CircularStrip(gpio,count)`、`SetMultiColors(vector<StripColor>)`（内部逐像素写 + `led_strip_refresh` 同步阻塞）、`SetBrightness`（会触发设备状态灯效，POV **不调用**，自行按像素缩放亮度）。

  * 64 颗刷新耗时 ≈ 64×24bit×1.25µs ≈ **1.92ms**，因此列间隔下限按 2ms 设计。

* **现有灯带模块** `deep-dog/led/` 是设备状态灯（GPIO38、24 珠、mode 0–5、MQTT/MCP），在 `CAN_COMM` 剖面下已裁掉；POV 不复用它，避免语义冲突。

* **编译剖面**：`board_features.h` 已有 `CAN_COMM/MOTOR/DOG/FULL` 四剖面与 `#ifndef` 兜底、依赖钳位；`EXT_PIN` 运行时模式由 `ext_pin/` 解析（`ResolveBootTarget/CommitApplied/RollbackMode`）。

* **板级编排**：`esp_sparkbot_board.cc` 构造顺序为 I2C→SPI→Display→按钮→触摸→手柄→`InitializeCamera()`（内部同时创建 `board_mqtt_`）→`InitializeExtPinModules()`→`InitializeTools()`。

* **MCP**：`mcp_server.h` 的 `Property` 支持 `kPropertyTypeInteger/String/Boolean`；`AddTool` 回调返回 `bool/int/string`。WS-MCP 单帧上限 **4096B**（`ws_mcp_config.h`），所以位图用 hex（1024 字符）而不是 64 行文本。

* **时钟**：`net/deep_dog_sntp.h` 提供 `DeepDogNowUnixSec()` / `DeepDogClockIsSynced()`；板级未设 TZ，POV 自行加 `+8h` 偏移。

* **主动播报**：`Application::WakeWordInvoke("pov_game:win")` 与 `face_greet` 同机制（`P02` 文档已确立），由云端 prompt 决定 TTS。

* **触摸**：`ITouchApp::OnEvent(TouchEvent)`，事件含 `button_id`(1–3) 与 `kShortPress/kLongPress/kDoubleClick…`；Dispatcher 定时 fan-out。

* **构建环境（本机）**：IDF v5.5 位于 `/Users/blue/opensource/esp-idf`（`source export.sh`）；`CONFIG_FREERTOS_HZ=100` → 1 tick=10ms，POV 的 2–4ms 列节奏必须用 `esp_timer_get_time()+esp_rom_delay_us` 精确定时，不能只用 `vTaskDelay`。

***

## 4. 硬件与物理约定

| 项     | 值/约定                                                                             |
| ----- | -------------------------------------------------------------------------------- |
| 灯带    | WS2812/GRB，DIN = **GPIO48**（`DEEP_DOG_POV_STRIP0_GPIO`），64 颗（`..._STRIP0_COUNT`） |
| 预留第二面 | `DEEP_DOG_POV_STRIP1_GPIO=GPIO38`、64 颗、`DEEP_DOG_POV_STRIP1_ENABLE=0`（本轮不启用）     |
| 图像坐标  | `row 0 = 远端/棒尖`，`row 63 = 握把端`；`col 0..63 = 扫描方向`；`flip_rows/flip_cols` 可翻转      |
| 列数    | `DEEP_DOG_POV_COLUMNS=64`，运行时可 8–64                                              |
| 列间隔   | 默认 4ms，可 2–20ms；帧时长 = cols × interval（64×4=256ms）                                |
| 亮度    | MCP 等级 0–8 → `scale = level * CAP / 8`，`CAP=128`；默认 4（≈64/255）                   |
| 供电    | 禁止从板载 5V 取全亮电流；建议独立 5V/4A、共地、1000µF 电容、330–470Ω 串阻、3.3V→5V 电平转换（74HCT125）        |
| 机械    | 5×10mm 亚克力棒；单面条贴正面；P2 正反各 1 条（并联同信号）；P3 正反各 2 条（同面并联，2 路独立）                      |

> **供电自检**：模式九「全亮」默认用彩色 + 亮度 4，且 `CAP` 限制到约 50%，避免课堂电池/USB 掉压复位。

***

## 5. 编译剖面与配置改动

### 5.1 `board_features.h`

1. 新增 `#define DEEP_DOG_PROFILE_POV 5`，并把 `#ifndef DEEP_DOG_PROFILE` 默认值改为 `DEEP_DOG_PROFILE_POV`。
2. 新增 `#elif DEEP_DOG_PROFILE == DEEP_DOG_PROFILE_POV` 预设块：

   * `DEEP_DOG_POV_ENABLE 1`、`DEEP_DOG_CAMERA_ENABLE 0`、`DEEP_DOG_WS_MCP_ENABLE 1`

   * `DEEP_DOG_CAN_ENABLE/MOTOR/DOG/ARM/UART/RS485/IO/AD/LED/SERVO/GIMBAL = 0`

   * `DEEP_DOG_VISION_HUB_ENABLE 0`、`DEEP_DOG_FACE_AI_ENABLE 0`、`DEEP_DOG_HANDLE_ENABLE 0`

   * `DEEP_DOG_TOUCH_APP_DOG_ENABLE 0`、`DEEP_DOG_TOUCH_APP_LOG_ENABLE 0`、`DEEP_DOG_TOUCH_APP_POV_ENABLE 1`

   * 保留 `DEEP_DOG_MQTT_ENABLE 1`、`DEEP_DOG_IMU_ENABLE 1`
3. 剖面隐含 `EXT_PIN` 兜底：POV 下 `#undef/#define DEEP_DOG_EXT_PIN_MODE = DEEP_DOG_EXT_PIN_NONE`、`MODE_STR "none"`。
4. 新增兜底默认：`DEEP_DOG_POV_ENABLE 0`、`DEEP_DOG_CAMERA_ENABLE 1`、`DEEP_DOG_TOUCH_APP_POV_ENABLE 0`。
5. 新增安全钳位：`#if DEEP_DOG_POV_ENABLE` → 强制 `CAN/MOTOR/DOG/ARM/UART/RS485/IO/AD/LED/SERVO/GIMBAL=0`（注释说明 38/48 独占）。

### 5.2 `config.h`

```c
/* 摇摇棒：POV 独占 38/48（不走 EXT_PIN 运行时模式） */
#ifndef DEEP_DOG_POV_STRIP0_GPIO
#define DEEP_DOG_POV_STRIP0_GPIO GPIO_NUM_48
#endif
#ifndef DEEP_DOG_POV_STRIP0_COUNT
#define DEEP_DOG_POV_STRIP0_COUNT 64
#endif
#ifndef DEEP_DOG_POV_STRIP1_GPIO
#define DEEP_DOG_POV_STRIP1_GPIO GPIO_NUM_38
#endif
#ifndef DEEP_DOG_POV_STRIP1_COUNT
#define DEEP_DOG_POV_STRIP1_COUNT 64
#endif
#ifndef DEEP_DOG_POV_STRIP1_ENABLE
#define DEEP_DOG_POV_STRIP1_ENABLE 0
#endif
```

### 5.3 `board_features.h` 的 `DEEP_DOG_WS_MCP_ENABLE` 默认条件（`ws-mcp/ws_mcp_config.h`）

把默认条件扩为 `(MOTOR && !DOG) || FACE_AI || DEEP_DOG_POV_ENABLE`，或由 POV 剖面直接定义 `1`（二选一，优先剖面定义，改动更小）。

***

## 6. 新模块 `main/boards/deep-dog/pov/`

> CMake 已 `GLOB_RECURSE` 收集本目录，新增 `.cc` **无需改 CMake**；include 用 `"pov/xxx.h"`。

| 文件                                   | 职责                                                                      |
| ------------------------------------ | ----------------------------------------------------------------------- |
| `pov_config.h`                       | 模块参数：rows/cols、默认间隔、亮度上限、颜色表、字库行偏移、波形/表情/游戏参数、任务栈/优先级/核                 |
| `pov_font.h/.cc`                     | 8×16 点阵字库子集（0-9、A-Z、`:`、`-`、`.`、空格、`<`/`>` 可选）+ `RenderText(...)` 居中排版  |
| `pov_icons.h/.cc`                    | 程序化绘制 64×64 彩色图标：花、心、星、太阳、彩虹、鱼、笑脸等；4 个表情（微笑/眨眼/惊讶/难过）；胜利烟花              |
| `pov_bitmap.h/.cc`                   | 64×64 单色位图 hex 解码（1024 hex → 512B → 1bit/px），严格校验与错误码                   |
| `pov_game.h/.cc`                     | 彩球消消乐状态机（与渲染/硬件解耦，便于测试）：球列表、生成、下落、发射、碰撞、叠加、胜负、速度                        |
| `pov_engine.h/.cc`                   | 扫描任务（精确列定时）、模式状态机、参数快照、颜色/亮度缩放、按列输出；持有 1–2 个 `CircularStrip`            |
| `pov_mcp.h/.cc`                      | 注册 12 个 `self.pov.*` 工具 → 调 engine；参数校验 + JSON 返回                       |
| `pov_init.h/.cc`                     | `DeepDogPovInit()` / `DeepDogPovGetEngine()`；设置胜利播报回调（`WakeWordInvoke`） |
| `touch_btn/apps/touch_app_pov.h/.cc` | `ITouchApp`：3 键映射（见 §9）                                                 |

### 6.1 引擎内部结构

```text
PovEngine
├── PovParams（mutex 保护）: mode, color_mode(solid/rainbow), color_, level_,
│                            cols_, interval_ms_, row_offset_, flip_rows_, flip_cols_, band_len_
├── frame_[64*64] uint8_t（调色板索引，4KB BSS）+ palette_[8]
├── scan task（core 1, prio 5, stack 5120）
│     loop: 精确等到下一列 → 锁内渲染一列 64 像素 → 解锁 → strip->SetMultiColors(col)
└── PovGame（独立状态机，按 1 帧步进）
```

* **定时**：`next_us += interval_us;` 差值 >12ms 用 `vTaskDelay`，否则 `esp_rom_delay_us` 忙等；若刷新超过间隔则顺延并告警（不补帧）。

* **刷新耗时**：init 后统计 min/avg/max 并 `ESP_LOGI`，用于现场调间隔。

* **亮度**：像素输出前 `v = v * scale / 255`；不调用 `CircularStrip::SetBrightness`（避免触发设备状态灯效）。

* **彩虹**：`color_mode=rainbow` 时按列/时间取 HSV 色相（图标/表情保留自带配色）。

* **模式 1/2/7/8/9**：列输出直接计算，不建帧；**3/4/5/6**：内容变化时重建 `frame_`，任务只读。

* **停止**：mode=off 时清屏并 50ms 空转，省 CPU。

* **线程安全**：MCP/触摸只改参数（engine 锁），扫描任务持锁渲染、释放锁后刷新；无锁反转。

### 6.2 模式定义与规则

| #  | mode 名    | 规则                                                       |
| -- | --------- | -------------------------------------------------------- |
| 0  | `off`     | 全灭                                                       |
| 1  | `dot`     | 每列只亮棒尖 1 颗（图像 row0）；挥动形成 1 像素细线                          |
| 2  | `surface` | 每列亮棒尖连续 `band_len` 颗（默认 8）；挥动形成“面”                       |
| 3  | `text`    | 依次显示 `0-9 A-Z`，每字居中，`hold=800ms`；`show_text` 可显示 1–8 个字符 |
| 4  | `clock`   | `HH:MM:SS`（8 字×8 列=64 列），本地时间=UTC+8；未同步显示 `--:--:--`     |
| 5  | `face`    | 4 个程序化表情循环，每个 2s                                         |
| 6  | `image`   | `show_bitmap` 显示 64×64 单色位图；`show_icon` 显示彩色内置图标         |
| 7  | `breathe` | 全条呼吸（2s 周期），颜色可调                                         |
| 8  | `marquee` | 长度 `band_len` 的亮块沿线跑动（默认每帧 1 格）                          |
| 9  | `solid`   | 全亮（按亮度缩放）                                                |
| 10 | `game`    | 彩球消消乐（见 §7）                                              |

### 6.3 字库与图标（POV-04 详写）

* 字库：`0-9 A-Z : - . 空格`，8 列宽 × 16 行高；大写渲染（小写自动转大写）。

* 垂直位置：`row_offset=24`（居中偏上，16 行占 10cm 左右），可 MCP 调 0–48。

* 图标（彩色、程序化）：`flower/heart/star/sun/rainbow/fish/smiley/dog_paw/trophy`；支持中英文别名（花/心/星/太阳/彩虹/鱼/笑脸/爪印/奖杯）。

* 位图：`hex` 1024 字符（64 行×16 hex，MSB 优先，1=亮），单色用当前颜色；长度/字符非法返回错误码 `E_BITMAP_LEN/E_BITMAP_CHAR`。

***

## 7. 模式十：彩球消消乐（规则定稿）

**画面**：row0=远端，row60=落底线，row63=玩家侧；球为 7×7 实心圆。

**颜色**（6 种，可说名称）：红、绿、蓝、黄、紫、橙；MCP 也接受英文。

**开局**：`game_start(total=25, speed=2)`；逐颗生成（不批量），在远端随机列出生，避开已有球附近列。

**移动**：按真实时间下落（与列间隔解耦）：

| 速度档   | 每行耗时  | 生成间隔 |
| ----- | ----- | ---- |
| 1     | 600ms | 6.0s |
| 2（默认） | 450ms | 5.0s |
| 3     | 320ms | 4.0s |
| 4     | 220ms | 3.0s |
| 5     | 150ms | 2.2s |

到达 `row60` 后停在底线（仍可被击中清除），不判负。

**发射**：`game_shoot(color)`；从 row62 沿“最近一颗球（row 最大）所在列”向上飞（每帧 8 行），无球时走中列。

**碰撞**：

* 同色 → 两球消失，`cleared++`，返回 `result=clear`；

* 异色 → **叠加**：被撞球记录第二种颜色（上下半圆双色），继续下落；返回 `result=stack`；

* 已叠加球再次被异色命中 → 用新色替换第二色（仍双色）；

* 击中双色球的任一颜色 → 整球清除；

* 未命中 → 飞出远端消失，返回 `result=miss`。

**胜利**：`spawned==total && cleared==total`（场上无球）→ `won=true`；显示 3s 胜利动画（烟花+奖杯），并回调 `announce("pov_game:win")`（内部走 `Application::WakeWordInvoke`，仅 idle 时触发）。

**语音联动**：`game_status` 返回 `{active,cleared,total,speed,won,colors,nearest}`，供云端念战况；胜利后云端按 prompt 夸奖并询问是否加速，用户同意则 `game_set_speed` 后再 `game_start`。

**其它**：`game_start` 可重开；触摸长按 2 号键也可开/停。

***

## 8. MCP 契约（`self.pov.*`，12 个工具）

| 工具               | 参数（类型/范围）                                                                      | 返回                                                             |
| ---------------- | ------------------------------------------------------------------------------ | -------------------------------------------------------------- |
| `get_status`     | —                                                                              | JSON：mode/color/level/cols/interval/row\_offset/flip/band/game |
| `set_mode`       | `mode` string：off/dot/surface/text/clock/face/image/breathe/marquee/solid/game | bool                                                           |
| `set_style`      | `r,g,b` int 0–255（可选）；`level` int 0–8（可选）；`color_name` string（可选，含 rainbow）    | bool                                                           |
| `set_timing`     | `columns` 8–64；`interval_ms` 2–20                                              | bool                                                           |
| `configure`      | `row_offset` 0–48；`flip_rows` bool；`flip_cols` bool；`band_len` 1–64            | bool                                                           |
| `show_text`      | `text` string（自动大写，1–8 字符）                                                     | bool                                                           |
| `show_icon`      | `name` string（中英文别名）                                                           | bool                                                           |
| `show_bitmap`    | `data` string（1024 hex）                                                        | bool（失败返回错误码字符串）                                               |
| `game_start`     | `total` 5–25（默认 25）；`speed` 1–5（默认 2）                                          | JSON                                                           |
| `game_shoot`     | `color` string（红/red…）                                                         | JSON：result/cleared/total/left                                 |
| `game_set_speed` | `level` 1–5                                                                    | bool                                                           |
| `game_status`    | —                                                                              | JSON                                                           |

**工具描述**用中英双语关键词（便于语音路由），如 `set_mode: 切换摇摇棒模式（点成线/线成面/文字/时钟/表情/画面/呼吸/跑马/全亮/消消乐）`。

**颜色名**：red/红、green/绿、blue/蓝、yellow/黄、purple/紫、cyan/青、orange/橙、pink/粉、white/白、rainbow/彩虹。

***

## 9. 触摸键映射（`touch_app_pov`）

| 键 | 短按                       | 长按（1s）                   |
| - | ------------------------ | ------------------------ |
| 1 | 下一个模式（1→10 循环）           | 亮度等级 +1（2→6 循环）          |
| 2 | 下一个颜色（含彩虹）               | 开/停消消乐（25 球，speed 3）     |
| 3 | 列间隔档位循环 `2/3/4/6/8/12ms` | 翻转 `flip_rows`（现场校正上下方向） |

> 触摸事件来自已有 Dispatcher；POV 方法内部加锁，线程安全。组合手势仍保留（`COMBO_CONSUME=0`）。

***

## 10. 板级集成（`esp_sparkbot_board.cc`）

1. 新增 include：`#if DEEP_DOG_POV_ENABLE #include "pov/pov_init.h" #include "pov/pov_mcp.h" #endif`。
2. 构造函数：

   * `InitializeDisplay()`/`InitializeButtons()` 之后、`InitializeTouchButtons()` 之前调用 `DeepDogPovInit()`（灯带尽早点亮）。

   * `InitializeExtPinModules()` 用 `#if DEEP_DOG_POV_ENABLE` 跳过（POV 独占 38/48），并打印 `ext_pins skipped (POV)`。
3. `InitializeCamera()`：用 `#if DEEP_DOG_CAMERA_ENABLE` 包住摄像头硬件初始化段；其后的 `board_mqtt_`/http/vision 创建逻辑保留（vision/http 在 POV 剖面为 0）。避免 POV 启动时摄像头重试阻塞/占内存。
4. `InitializeTools()`：`#if DEEP_DOG_POV_ENABLE RegisterPovMcpTools(mcp_server, DeepDogPovGetEngine()); #endif`。
5. 触摸注册：`#if DEEP_DOG_TOUCH_APP_POV_ENABLE touch_dispatcher_.Register(&touch_app_pov_); #endif`，新增成员 `TouchAppPov touch_app_pov_;`。

> 所有改动均在 `main/boards/deep-dog/` 内，符合板级隔离规则。

***

## 11. 语音播报契约（云端 prompt）

设备 → 云端：`SendWakeWordDetected` 的 `text` = `pov_game:win`（与 P02 `face_greet:` 同机制）。

云端（小智/自建服）prompt 约定（写入 POV-03）：

1. 当 `listen.detect.text` 以 `pov_game:` 开头 → 先调用 `self.pov.game_status`；
2. 若 `won=true` → 用 6 岁小朋友能懂的话夸奖（“哇！你把 25 颗彩球都消灭啦，太厉害了！”），并问“要不要再来一局更快的？”；
3. 用户同意 → `self.pov.game_set_speed(level+1 或 5)` + `self.pov.game_start(25, speed)`；
4. 用户说“发射红色/蓝色…” → `self.pov.game_shoot(color)`，根据返回的 `result` 给短反馈（clear：棒！/ stack：哎呀叠住了 / miss：再试一次）。

***

## 12. 长期产品形态规划（POV-05 详写）

### P1（本轮）单条单面

* GPIO48 + 64 珠；固定时间扫描；10 个模式；MCP + 触摸；亮度/供电保护。

* 代码预留 `PovSurfaceConfig[]`（gpio/count/mirror）与 `strip1` 宏，但只启用 1 面。

### P2 双面双条（2 IO）

* GPIO48/38 各自一条 64 珠，软件 = 2 个 `PovSurface`（各自独立 `CircularStrip` + 列缓冲）。

* 内容组合模式：

  * `mirror`：两面同一画面，背面 `flip_cols` 镜像（亚克力棒正反都能看）；

  * `dual-layer`：A 面背景（如彩虹/呼吸），B 面前景（文字/图标）；

  * `interleave`：两面交替列，等效列数翻倍（需同步时序）。

* 机械：5×10mm 亚克力棒正反面贴条，开槽走线；供电并联。

### P3 四条（2 IO / 4 条物理灯带）+ IMU 同步

* 同面 2 条**数据线并联**（同一 IO 驱动 2 个 DIN，加缓冲/串阻），两面共 4 条 = 仍是 2 路逻辑面。

* `PovSurface` 增加 `parallel_children` 描述（同信号多物理条，软件仍 1 路）。

* IMU（BMI270）摆动同步：检测换向/峰值，摆动起点重置 col0、回程 `flip_cols`，显著提升可读性；可按摆幅自适应列间隔。

* 可选 128 列 / 更长棒身；电池 + 磁吸充电；结构散热与配重。

**扩展性原则**：渲染只依赖 `rows/cols` 与 `PovSurface`，不写死 1 条；所有模式输出“按列 RGB”，新增面/条不改模式代码；配置文件集中 GPIO/条数/镜像。

***

## 13. 实施步骤（顺序）

1. **文档**：新建 `pov/` 5 份需求文档 + `pov/README.md`；更新 ROADMAP/FEATURES/TESTS/CONVENTIONS/FEATURE\_FLAGS/板级 README。
2. **配置/剖面**：改 `board_features.h`、`config.h`、`touch_config.h`、`ws_mcp_config.h`（如需要）。
3. **基础驱动**：`pov_config.h`、`pov_font`、`pov_icons`、`pov_bitmap`。
4. **渲染引擎**：`pov_engine`（任务 + 模式 1–9 + 参数/亮度/彩虹）。
5. **游戏**：`pov_game`（状态机）接入 engine 模式 10 + 胜利回调。
6. **控制层**：`pov_mcp`（12 工具）、`touch_app_pov`、`pov_init`。
7. **板级集成**：`esp_sparkbot_board.cc`（init/MCP/触摸/跳过 ext\_pin/相机裁剪）。
8. **测试脚本**：新增 `scripts/deep_dog/tests/cases/tc_pov.py`（WS-MCP：工具存在、模式切换、样式/时序、文字/图标/位图、游戏开/射/速/状态）。
9. **编译 → 烧录 → 监控 → 修复**，循环直到日志无 `ESP_LOGE`、无 panic、各模式切换正常。
10. **收尾**：把 `DEEP_DOG_POV_DEBUG_DUMP` 关回 0；补 `docs/ll/LL-0xx`（如遇到时序/编译坑）。

***

## 14. 验证方案

### 14.1 编译/烧录/监控（本机）

```bash
source /Users/blue/opensource/esp-idf/export.sh
idf.py build
idf.py -p /dev/cu.usbmodem* flash
idf.py -p /dev/cu.usbmodem* monitor   # 观察 10-15s 后停止
```

期望日志：

* `pov init gpio=48 rows=64 cols=64 task_core=1`

* `pov refresh us: min/avg/max ≈ 1900/2000/2300`

* `pov mode=dot ...`；`ext_pins skipped (POV)`

* 无 `ESP_LOGE` / panic / WDT；WiFi/音频/MCP 正常。

### 14.2 自动 MCP（WS-MCP，POV 剖面已开 8080）

```bash
python scripts/deep_dog/tests/run.py --case pov   # 或按 README 指定 IP
```

覆盖：12 个工具存在；`set_mode` 全模式回读；`set_timing`/`set_style`/`configure`；`show_text/icon/bitmap`；`game_start→shoot(对/错色)→status→set_speed`。位图 hex 1024 字符 < 4096 帧限制。

### 14.3 实物验收清单（用户）

* [ ] 模式1：挥动看到一条细横线；模式2：看到 8 颗厚的“面”

* [ ] 模式3：0-9/A-Z 逐个出现；模式4：时钟秒数跳动；模式5：4 个表情 2s 切换

* [ ] 模式6：语音“看一朵花/爱心/星星”能出现图标；位图接口可用（大模型/脚本注入）

* [ ] 模式7/8/9：呼吸、跑马、全亮正常且亮度可调

* [ ] 模式10：球逐颗从远端过来；说“发射红色”同色消除、异色叠加；25 球清完自动夸奖并询问加速

* [ ] 触摸 3 键短/长按符合 §9；`flip_rows` 能校正上下方向

* [ ] 全亮不重启/不掉压（供电合规）

***

## 15. 风险与对策

| 风险                           | 对策                                                             |
| ---------------------------- | -------------------------------------------------------------- |
| 64 颗刷新 ≈1.92ms，列间隔过小导致抖动     | 下限 2ms；启动打印实测刷新耗时；超时顺延不补帧                                      |
| `FREERTOS_HZ=100` 无法精确 delay | 专用任务 + `esp_timer_get_time` + `esp_rom_delay_us` 忙等            |
| 无位置同步，图案随挥动漂移/回程镜像           | P1 接受；`flip_cols` + 可调间隔；P3 IMU 相位同步                           |
| 全白电流过大                       | 亮度上限宏 + 默认低亮度 + 文档强制外接电源                                       |
| 灯珠方向/镜像装反                    | `flip_rows/flip_cols` MCP/触摸现场校正                               |
| WS-MCP 4096B 帧限制             | 位图用 hex（1KB），不用 64 行文本                                         |
| POV 剖面改变默认，CAN 功能不可用         | 文档明确切回方式；CAN 相关代码保留，仅剖面裁剪                                      |
| 云端 TTS 不按预期播报                | 复用 P02 已验证的 `WakeWordInvoke` 机制 + prompt 契约 + `game_status` 兜底 |

***

## 16. 待确认/默认值（若无异议按此实现）

1. 字库 8 列×16 行、大写渲染（小写自动转大写）。
2. 默认模式 `dot`、默认颜色天蓝(0,180,255)、亮度 4、列 64、间隔 4ms。
3. 时钟时区 UTC+8（编译期宏，后续可加 MCP）。
4. 消消乐暂不判负，球到底线停留可继续清除；胜利才播报。
5. 本轮不做 MQTT/datapoint/前端同步；后续需要再按 deep-trace 规则补。

