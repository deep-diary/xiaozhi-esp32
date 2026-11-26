# POV 挥动触发同步 + 消消乐发射体 实施计划

> 需求出处（先文档后代码）：
> - [POV-02 渲染与模式](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/docs/requirements/pov/POV-02-render-modes.md)
> - [POV-03 控制/MCP](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/docs/requirements/pov/POV-03-control-mcp.md)
> - [POV-05 产品路线](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/docs/requirements/pov/POV-05-product-roadmap.md)

## 一、目标与范围

1. **挥动触发同步（视觉暂留的“触发点”）**：检测到摇晃方向反转后，才从第 0 列开始画一帧，两个方向都触发；静止时不画（避免糊成一片）。
2. **彩球队列连续**：后端不再每隔几格空一格，而是首尾相接连续爬向近端。
3. **发射体动画**：说颜色后从近端射出一颗同色球，速度比来球快，碰到最近来球后判定（同色消除/异色叠加）。
4. **发射时不出声**：只通过云端 prompt 约定——识别到发射意图时只调工具、不说话（用户已确认：仅改 prompt，仅发射指令静音）。

不涉及：双面新硬件、MQTT 新契约、128 列。

## 二、现状分析（已核对代码）

| 位置 | 现状 |
|---|---|
| [pov_engine.cc#L203-L313](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/pov/pov_engine.cc#L203-L313) | `TaskLoop` 按 `col` 固定 4ms 自由扫描，闪烁/重影与挥动不同步 |
| [pov_engine.cc#L554-L613](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/pov/pov_engine.cc#L554-L613) | `SampleSwingLocked` 只按角速度符号翻列顺序，没有“何时开始画”的触发 |
| [imu_switch.cc#L92-L166](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/sensor/imu_switch.cc#L92-L166) | 100Hz（10ms）采样，`GetLatest()` 提供六轴快照（accel m/s²、gyro dps） |
| [imu_sensor.h#L9-L17](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/sensor/imu_sensor.h#L9-L17) | 原始数据含加速度与角速度，两路都可用 |
| [pov_game.cc#L87-L126](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/pov/pov_game.cc#L87-L126) | 生成用 `next_spawn_ms_`（2.2~6s）→ 球间隔数格；`Shoot` 立即判定，无发射体 |
| [pov_engine.cc#L878-L905](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/pov/pov_engine.cc#L878-L905) | 游戏按 `b.pos == iy` 静态渲染，尚无发射体绘制 |
| [pov_mcp.cc#L139-L169](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/pov/pov_mcp.cc#L139-L169) | 13 个 `self.pov.*` 工具；`game_shoot` 描述为立即出结果 |
| [application.cc#L499-L531](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/application.cc#L499-L531) | 云端 TTS 包只在 `kDeviceStateSpeaking` 入队；设备端无持久静音接口 → 发射静音只能靠 prompt |

### 触发信号评估：角速度 vs 加速度

**结论：用角速度（gyro）做方向判定，加速度只作辅助门限。**

- 角速度是“挥动方向/速度”的直接测量：正负号翻转 = 反向，幅值 = 当前挥速；两个方向天然可区分。
- 加速度（去重力后的线性加速度）在换向瞬间幅值最大、且相位比速度超前 ~90°，用它判“何时反向”容易提前/误判；手持时还叠加手腕平移与重力，噪声更大。
- 因此：`方向 = sign(gyro[axis])`，`触发 = 方向翻转 && |gyro| ≥ min_dps`（带 80ms 去抖）。加速度不参与方向判定。

## 三、方案设计

### 3.1 挥动触发同步（仅“挥动类”模式）

适用模式：`dot / surface / text / clock / face / image`。
不适用：`solid / breathe / marquee / game`（静态可玩，保持连续刷新）。

**状态机（POV 任务内，新增成员）**

```text
IDLE(未挥动) --|g|≥min_dps--> ARMED(dir=sign(g))
ARMED --方向翻转且|g|≥min_dps--> SCANNING(dir=新方向, col=0, 记录半周期)
SCANNING --画满 cols--> BLANK(熄灭) --> 等待下一次翻转
SCANNING --中途再翻转--> 立即重新开始 SCANNING(dir=新方向)
IMU 不可用 / trigger 关闭 --> 保持现有自由扫描
```

**关键规则**

| 规则 | 取值/做法 |
|---|---|
| 触发阈值 | `DEEP_DOG_POV_TRIGGER_MIN_DPS`，默认 **35 dps** |
| 去抖 | `DEEP_DOG_POV_TRIGGER_DEBOUNCE_MS`，默认 **80ms** |
| 轴 | 复用 `SWING_AXIS`（0=自动取 max\|g\|，1/2/3 固定），**一帧内锁定** |
| 方向映射 | `dir=sign(g)*invert`；`dir>0` 正向（col 0→63），`dir<0` 反向（63→0）；再叠加 `flip_cols_` |
| 自适应列间隔 | `interval_us = clamp(上次半周期_us × 85% / cols, 2ms, 20ms)`；首次未知时用当前 `interval_ms_` |
| 半周期测量 | 相邻两次触发（反向）时间差；滑动平均（如 0.7 旧 + 0.3 新） |
| 画完 | 写一次全黑（清除残影），等待下一次触发 |
| 采样延迟 | 100Hz 快照 → ≤10ms 启动误差（可接受；不额外加重 I2C 轮询） |
| 关闭/回退 | `trigger_enable=0` 或 IMU 未就绪 → 原自由扫描逻辑（含原 `swing_reverse_`） |

**代码落点**

- `pov/pov_config.h` 新增：`TRIGGER_ENABLE_DEFAULT(1)`、`TRIGGER_MIN_DPS(35)`、`TRIGGER_DEBOUNCE_MS(80)`、`TRIGGER_SPAN_PERCENT(85)`。
- `pov/pov_engine.h` 新增成员：`trigger_enable_`、`trigger_armed_`、`trigger_dir_`、`trigger_axis_locked_`、`scanning_`、`scan_col_`、`last_reversal_us_`、`half_period_us_`、`trigger_interval_us_`。
- `pov/pov_engine.cc`：
  - `TaskLoop` 分支：`trigger_enable_ && IsSweptMode(mode_)` 走触发状态机；否则走原逻辑。
  - 新增 `UpdateTriggerLocked(now_us)`（采样 gyro、判翻转、算半周期/间隔）、`StartFrameLocked(dir)`、`BlankStripLocked()`。
  - 触发模式下不再用 `swing_reverse_` 翻列；方向由 `trigger_dir_` 决定。
  - `StatusJson` 增加：`trigger_enable`、`trigger_active`、`trigger_dir`、`trigger_g`、`trigger_interval_ms`、`half_period_ms`。
- `pov/pov_mcp.cc` 新增第 **14** 个工具：
  - `self.pov.set_trigger(enable, axis, min_dps)`：`enable` -1不变/0关/1开；`axis` -1不变/0自动/1x/2y/3z；`min_dps` -1不变/10~200。

### 3.2 彩球队列连续

[pov_game.cc](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/pov/pov_game.cc) 改为**按步生成**：

- 删除 `next_spawn_ms_/SpawnMs()` 逻辑。
- 每次 `Update` 移动后：若 `spawned_ < total_` 且（无球 或 队尾 `pos >= 1`）→ 立即在 `pos=0` 生成下一颗。
- 效果：每隔一个 `StepMs` 补一颗，形成首尾相接的连续队列（不需要挥动，静态可玩）。

### 3.3 发射体动画（异步判定）

`PovGame` 新增：

```cpp
bool shot_active_ = false;
int shot_pos_ = -1;
uint8_t shot_color_ = 0;
uint32_t shot_last_step_us_ = 0;
char last_result_[8] = "none";   // clear/stack/miss/fire/busy
bool ShotActive() const;
int ShotPos() const;
int ShotColor() const;
const char* LastResult() const;
```

规则：

| 项 | 设计 |
|---|---|
| 发射起点 | `pos = length-1`（近端/玩家侧） |
| 发射速度 | `ShotStepMs = max(60, StepMs()/2)`（比来球快一倍） |
| 移动 | 每 `ShotStepMs` 向远端移动 1 格（`shot_pos_--`） |
| 碰撞 | `shot_pos_ <= 最近球.pos`（最近球 = `balls_.front()`）或 `shot_pos_ < 0` |
| 同色 | 删除该球、`cleared++`、`last_result=clear` |
| 异色 | 设为双色球（`c2=该色, stacked=true`）、`last_result=stack` |
| 场上无球 | 飞出远端、`last_result=miss` |
| 再发射 | 飞行中再调用 → 返回 `busy`（不排队，AI 可让用户再来一次） |
| 胜负 | 清除后满足 `cleared==total` → `won`；球到近端 → `lost` 并取消飞行中的球 |
| 渲染 | 发射体 LED 用 `kPovColors[shot_color]`；命中处白色闪 250ms |
| `game_shoot` 返回 | 立即返回 `result=fire`（或 `busy/won/lost/inactive/error`），不再同步出 clear/stack |
| 结果查询 | `game_status` 增加 `shot:{active,pos,color}` 与 `last_result` |

### 3.4 发射时不出声（仅云端 prompt）

在 [POV-03](file:///Users/blue/Desktop/working/xiaozhi-esp32/main/boards/deep-dog/docs/requirements/pov/POV-03-control-mcp.md) 的云端 prompt 增加约定：

```text
游戏进行中（game.active=true）：
- 用户说“发射红色/红色/蓝色…”：只调用 self.pov.game_shoot(color=…)，不要输出任何文字、
  不要解释、不要报颜色、不要安慰——本轮回复必须为空（不要说话）。
- 返回 result=fire/busy 时同样不要说话。
- 用户问“战况/加速”或通关时，正常语音回答。
```

> 设备端现状：无持久静音 API，TTS 由云端生成；因此本次**只改 prompt**（用户已确认）。

## 四、需求文档更新（先于代码）

1. `POV-02`：
   - “扫描方向与 IMU”补充**触发同步**状态机、阈值、自适应列间隔、静止熄灭、仅挥动类生效。
   - 模式 10：改为“连续队列 + 异步发射体”，更新规则表与验收。
2. `POV-03`：
   - 工具表从 13 → **14**，新增 `self.pov.set_trigger`。
   - `game_shoot` 返回 `fire/busy`；`game_status` 增加 `shot/last_result`。
   - 云端 prompt 增加“发射时不出声”。
3. `POV-05`：P3 的“IMU 摆动同步”标记为**本次部分落地**（时间扫描的触发/回程已做，峰值自适应留后续）。
4. `catalog/FEATURES.md`：新增
   - `F1473` 挥动触发同步（WS-MCP/内部，已实现）
   - `F1474` 消消乐连续队列 + 发射体（WS-MCP，已实现）
   并更新 `F1463` 描述。
5. `catalog/TESTS.md` + `scripts/deep_dog/tests/cases/tc_pov.py`：
   - 工具数 13 → 14；新增 `TC1473-pov-trigger`（set_trigger + status 字段）。
   - `TC1463` 允许 `fire/busy`，随后轮询 `game_status` 至 `shot.active=false`，断言 `last_result ∈ {clear,stack,miss}`。
   - 新增 `TC1474-pov-game-projectile`（开局→发射→碰撞结果）。
6. `pov/README.md` 工具数 13 → 14；`FEATURE_FLAGS.md` 增加触发同步开关说明。

## 五、假设与决策

- 触发默认**开启**（`TRIGGER_ENABLE_DEFAULT=1`）；静止时挥动类模式熄灭。现场可用 `set_trigger(enable=0)` 回退自由扫描。
- 方向以 gyro 符号为准，不用加速度判向；阈值默认 35dps，可 MCP 调。
- 自适应列间隔按“上一次半周期”预测；首帧用当前 4ms，允许第一帧略有偏差。
- 触发模式下若一帧未画完就反向，直接丢弃剩余列并重新开始，避免拉伸变形。
- 发射体单发；飞行中再次发射返回 `busy`。
- 语音静音仅靠云端 prompt，固件不做 TTS 拦截。

## 六、验证步骤

1. `idf.py build`（默认 `STRIP1_ENABLE=0`，双面路径不参与）。
2. `idf.py -p /dev/cu.usbmodem101 flash`。
3. `idf.py monitor` 观察：`pov trigger enabled`、无 panic/WDT、`pov scan behind` 不刷屏。
4. 跑 POV 用例：`python scripts/deep_dog/tests/run.py --discover none --device-id 1051db847e88 --device-ip <ip> --domain pov`，期望全 PASS（含新增 TC1473/TC1474）。
5. 实物：
   - 静止时挥动类模式不显示；左右来回挥动，每次半程出现**一帧清晰、不重影**的画面，正反方向都不镜像。
   - 消消乐：球首尾相接连续爬来；说颜色后看到同色小球从近端快速飞向目标并消除；异色则叠成双色球。
   - 说颜色时 AI 不说话（prompt 生效）；问战况/通关仍正常语音。

## 七、改动文件清单

| 文件 | 改动 |
|---|---|
| `pov/pov_config.h` | 触发同步参数宏 |
| `pov/pov_engine.h` / `.cc` | 触发状态机、自适应间隔、静止熄灭、发射体渲染、状态字段 |
| `pov/pov_game.h` / `.cc` | 连续生成、发射体状态机、异步结果 |
| `pov/pov_mcp.cc` | 新增 `set_trigger`（14 工具）、更新描述 |
| `pov/README.md`、`FEATURE_FLAGS.md` | 工具数/开关说明 |
| `docs/requirements/pov/POV-02/03/05` | 规则与 prompt |
| `docs/requirements/catalog/FEATURES.md`、`TESTS.md` | F1473/F1474、TC1473/TC1474 |
| `scripts/deep_dog/tests/cases/tc_pov.py` | 用例更新 |
