# POV-09 · 默认七彩流光 / 音量识音修正 / 上一个模式 / 动感秀

| 项 | 内容 |
|----|------|
| 路线图 ID | POV-09 |
| 状态 | 本轮实施 |
| 依赖 | [POV-02](./POV-02-render-modes.md) · [POV-03](./POV-03-control-mcp.md) · [POV-07](./POV-07-sound-and-ambient.md) · `main/audio`（`AudioService`） |

> 目标：默认观感直接“好看”（七彩流光）、识音默认可用且方向正确、模式可双向切换，并新增一个可循环试效果的**动感秀**模式。

## 1. 默认七彩流光（全模式）

- 引擎默认取色改为 **rainbow**（`color_mode_` 默认 `kRainbow`，宏 `DEEP_DOG_POV_DEFAULT_COLOR_MODE_RAINBOW`）。
- 取色规则沿用 POV-02：
  - **挥动类**（`dot/surface/text/clock/words/speak*/image`）：色相随列变化 → 一次挥动一道彩虹弧；
  - **静态类**（`solid/breathe/marquee`）：`SlowRainbow` 色相随时间缓慢旋转 + 沿线固定色差 + 亮度起伏；
  - **自带动态色**（`flow/sparkle/show`）：彩虹模式下色相随位置/时间流转；
  - **识音（sound）**：彩虹模式按点亮的灯位取色相。
- **例外（保留功能色，不强制彩虹）**：表情 `face`、图标/位图 `image`、消消乐球与胜利动画、猜单词对/错闪（绿/红）、判分 ✓/✗。
  原因：这些模式的语义靠颜色区分，彩虹化会破坏可识别性。
- 用户仍可用 `set_style(color_name=红/绿/.../彩虹)` 改回单色；`set_style(r,g,b)` 会切到 solid（保持既有语义）。

## 1.2 开机默认模式 = `solid`（静态彩虹温柔渐变）

- 原先开机进 `dot`：静止不挥动时，64 个列时间片都把**同一颗物理灯**写成不同色相（按列取色），
  每 256ms 内换色 64 次，观感就是“一闪一闪”。
- 改为开机默认 `solid`（`DEEP_DOG_POV_DEFAULT_MODE_NAME "solid"`，`pov_init` 与引擎默认值一致）：
  每列内容相同 → 整条灯带呈**稳定竖向彩虹渐变**，色相 12s 缓慢旋转、亮度 5s 轻微起伏（`SlowRainbow`），
  即“静态彩虹色温柔渐变”。
- 触摸/语音切到 `dot` 等模式的行为不变（挥动时才成像）。

## 1.3 `dot` / `surface` 的彩虹改为按行取色（消除闪烁）

- 原实现把 `dot/surface` 归入“挥动类”，彩虹色相按**列**取：静止时整帧 64 列依次把**同一颗/同一段灯**
  写成 64 个不同色相 → 视觉上快速换色，即“一闪一闪”。
- 改为归入“静态类”：色相按**行**取（`SlowRainbow`，沿灯带 120° 色差 + 12s 缓慢旋转 + 25%/5s 亮度起伏），
  静止时是稳定的竖向彩虹渐变；挥动时每列内容一致，仍呈同一道彩虹面。
- 其余 `text/clock/words/speak/image` 仍按列取色（只在挥动成像时可见，不受影响）。

## 1.4 `surface` 线宽（`band_len`）默认 8 → 32

- `DEEP_DOG_POV_DEFAULT_BAND_LEN` 默认改为 **32**：一次挥动得到更厚的一片“面”，低龄段观感更明显。
- `set_style(band_len)` 仍可现场 1–64 调整；`marquee` 亮块长度同源。

## 2. 识音亮灯：默认音量 + 方向修正

### 2.1 默认映射

- 默认 `source=0`（**音量**），由宏 `DEEP_DOG_POV_SOUND_SOURCE_DEFAULT 0` 固定；`set_sound(source=1)` 才切音高。
- 映射保持：`lit = clamp(level × rows × gain/100 / 60, 0, rows)`，`level` 为 0–100 的麦克风 RMS 电平。

### 2.2 排查结论（用户反馈“亮灭像反了”）

代码层面**电平映射没有反相**：`level↑ → lit↑`，渲染 `iy < lit`。真正的偏差在于**逻辑行与物理灯珠顺序相反**——逻辑 `row0=远端`，而灯珠数据入口（LED0）在**近端/下端**，两者叠加后点亮方向与实物观感不符（2.3 按实物纠正为“物理近端先亮”）。除此之外还有三个数据层面的问题：

| 现象 | 根因 |
|------|------|
| 安静时也常亮一截、说话反而变少/忽多忽少 | `AudioInputTask` 只在**唤醒词/AFE 运行**时才读麦；空闲时完全不读，`input_level_` 冻结在旧值。未开会话时灯反映的是“上一次会话的残留” |
| 刚进 `sound` 模式先亮一大段再回落 | `sound_lit_` 未在进入模式时清零，沿用上一模式/上次会话的值 |
| TTS 播报时麦克风无数据，灯冻在最后电平 | 没有“数据是否新鲜”的判断，旧值被当实时值 |

### 2.3 修正

- **空闲输入监听**：`AudioService` 新增事件位 `AS_EVENT_INPUT_MONITOR_RUNNING` 与 `EnableInputMonitor(bool)`；
  `sound` 模式下常开，空闲也持续 10ms/160 点读麦（只统计电平与采样环，**不喂 AFE**，不影响唤醒/对话）。
  退出 `sound` 模式立即关闭，恢复原有省电行为（`ReadAudioData` 自身会在需要时拉起 codec 输入）。
- **电平时间戳**：`AudioService` 记录 `input_level_ms_` 并暴露 `GetInputLevelMs()`；引擎侧若超过 `SOUND_STALE_MS`（默认 600ms）
  没有新数据则视为无声（`target=0`），避免 TTS/无麦时冻结。
- **进入模式重置**：`sound_lit_/sound_level_/sound_pitch_hz_/pitch_conf_hits_/sound_last_us_` 归零，保证首帧从“全灭”开始随音量增长。
- **方向（本轮按实物纠正）**：灯珠数据入口在**近端/下端**（LED0）。渲染改为“物理近端先亮”：
  `flip_rows=1` 时取逻辑行 `rows-lit..rows-1`（映射到物理 LED0..lit-1），`flip_rows=0` 时取 `0..lit-1`；
  即音量变大时灯从**近端（手持端/竖起来的下端）向远端/上端**增长。

## 3. 切换上一个模式

- 新增 `PovEngine::PrevMode()` / `PrevModeJson()`，与 `next_mode` 对称（`0 ↔ 16` 循环）。
- MCP 新增 `self.pov.prev_mode` → `{"mode","index"}`。
- 触摸键 1 短按仍为“下一个模式”（长按亮度不变）；上一个模式走语音/云端。

## 4. 新模式 16：动感秀（`show`）

> 目的：一次性看到 12 种自创动感氛围，便于后续挑一个固定下来。整条灯带 1 维渲染，不依赖列/挥动。

| # | 效果 | 规则 |
|---|------|------|
| 0 | 彩虹行波 `wave` | 色相 = `3×iy + 120×t`，亮度叠加 `0.75+0.25×sin` 的慢呼吸，整条像流动的彩带 |
| 1 | 心跳扩散 `pulse` | 以中点为中心的双向亮环，周期性向外扩散，色相每拍 +40°；节拍 90BPM |
| 2 | 对撞火花 `collide` | 两束亮头从两端对冲，相遇时整条闪一次暖白再渐隐，随后反向再来 |
| 3 | 双向旋涡 `vortex` | 两条亮带相向绕行（一顺一逆），尾部按距离渐变，色相随时间旋转 |
| 4 | 流星雨 `rain` | 多颗（8）不等速流星自远端扫向近端，尾迹 12 颗渐隐，每颗色相由哈希决定 |
| 5 | 呼吸虹彩 `aura` | 全条彩虹 + 整体亮度呼吸（3s），叠加沿灯带缓慢移动的亮斑 |
| 6 | 追逐流光 `chase`（新增） | 3 个等间距亮点沿整条**循环**追逐（首尾相接），尾迹按距离衰减，色相随位置 + 时间流转 |
| 7 | 彗星往返 `comet`（新增） | 单颗亮头沿灯带**往返**（三角波），长尾 18 颗按幂次衰减，色相随头部位置变化 |
| 8 | 心跳涟漪 `ripple`（新增） | 每 1.6s 从中点向两端推出一圈亮环（环厚约 3 灯，距离衰减 + 整体淡出），多环自然叠加 |
| 9 | 萤火虫 `firefly`（新增） | 8 个**暖黄**光点各自慢速漂移 + 独立正弦呼吸，低亮度、不刺眼 |
| 10 | 剧院跑灯 `theater`（新增） | 经典「3 亮 5 灭」等间距跑灯，每 120ms 走一格，色相缓慢旋转 |
| 11 | 闪电 `lightning`（新增） | 每 3.2s 整条**冷白闪**一次（120ms 淡出），期间随机分段微亮，像远处雷雨 |

- 段时长 `DEEP_DOG_POV_SHOW_SEG_MS`（默认 5000ms），12 段循环 = 60s。
- `set_show(effect)`：`-1` 恢复自动循环，`0..11` 固定单一效果；`get_status` 增 `show_effect`（0–11）与 `show_effect_name`。
- 渲染用 `now_ms_` + `iy`，与列无关；不参与挥动触发；全部只用 1 维位置 + 时间，无额外内存。

## 5. 工具与状态增量

| 项 | 内容 |
|----|------|
| 新工具 | `self.pov.prev_mode`、`self.pov.set_show(effect)`（工具总数 23 → 25；其中云端可见 20、本地专用 5，见 [POV-03 §云端工具预算](./POV-03-control-mcp.md)） |
| `set_mode` | 模式列表追加 `show`（动感秀） |
| `set_sound` | 描述默认 `0=音量`；`source` 缺省不再切换 |
| `get_status` | 增 `show_effect / show_effect_name`；`color_mode` 默认 `rainbow` |

## 6. 验收

- [ ] 开机默认 `mode=solid` + `color_mode=rainbow`：静止时整条呈稳定彩虹渐变（不闪）；
      `dot/surface/text/clock/solid/breathe/marquee/flow/sparkle/show` 均为七彩
- [ ] 静止时 `dot/surface` 也是稳定彩虹（无闪烁）；`surface` 默认线宽 32 灯
- [ ] `face/image/game/words 闪` 仍保留功能色
- [ ] 安静时 `sound` 模式全灭；说话时灯从**近端（LED0/下端）向远端**增长，停止后 1s 内回落熄灭
- [ ] TTS 播报期间无麦克风数据 → 1s 内衰减熄灭（不冻结）
- [ ] `next_mode` / `prev_mode` 互为逆操作（含 0↔16 回绕）
- [ ] `show` 模式 12 种效果每 5s 自动切换（60s 一轮）；`set_show(3)` 固定第 4 种；`set_show(-1)` 恢复循环
- [ ] WS-MCP 25 工具可见；POV 域用例全 PASS
