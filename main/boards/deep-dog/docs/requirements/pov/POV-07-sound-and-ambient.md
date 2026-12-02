# POV-07 · 识音亮灯与氛围灯效

| 项 | 内容 |
|----|------|
| 路线图 ID | POV-07 |
| 状态 | 本轮实施 |
| 依赖 | [POV-02](./POV-02-render-modes.md) · `main/audio`（`AudioService`） |

> 目标：不挥动也能玩的两种“动态灯”——**听声音亮灯**（互动）与**氛围灯效**（摆件）。

## 1. 模式 9：识音亮灯（`sound`）

### 数据来源

- `AudioService::AudioInputTask` 在 idle（唤醒词运行）时持续读 10ms/160 点单声道 PCM。
- **空闲输入监听（POV-09 修正）**：若唤醒词/AFE 均未运行，输入任务原本阻塞在事件组上，`input_level_` 会冻结。
  新增事件位 `AS_EVENT_INPUT_MONITOR_RUNNING` + `EnableInputMonitor(bool)`，`sound` 模式下常开：
  空闲也按 10ms 持续读麦，只更新电平/采样环，**不喂 AFE**，退出 `sound` 即关闭（恢复省电）。
- 电平带时间戳 `input_level_ms_`（`GetInputLevelMs()`）；引擎侧超过 `600ms` 无新数据 → 视为无声。
- 新增轻量接口：
  - `int GetInputLevel() const;` → 最近 10ms RMS 映射到 0–100；
  - `void EnableSampleTap(bool);` → 按需分配 2048 点环形缓冲（4KB，仅音高模式启用）；
  - `bool CopyRecentSamples(int16_t*, int n) const;` → 取最近 n 个采样（n ≤ 1024）。
- **不改音频任务优先级**（避免 LL-012 回归）；TTS 播放期间没有麦克风数据 → 灯自然熄灭（预期）。

### 两种映射（`set_sound(source, gain)`）

| source | 输入 | 映射到灯数 |
|--------|------|-----------|
| `0` 音量（**默认**，`DEEP_DOG_POV_SOUND_SOURCE_DEFAULT`） | RMS 0–100 | `lit = clamp(level × rows × gain/100 / 60, 0, rows)` |
| `1` 音高 | 自相关基频 80–1000Hz | `lit = rows × log(f/80) / log(1000/80)` |

### 反相反馈的排查结论（POV-09）

用户反馈“安静时远端亮一截、说话反而变少”。核对代码后确认**映射本身无反转**：
`level↑ → lit↑`，渲染 `iy < lit`（`row0=远端`）→ 点亮从远端向近端增长。真实原因是：

1. 空闲时输入任务阻塞、不读麦 → `input_level_` 是上一次会话的**残留值**；
2. 进入 `sound` 模式时 `sound_lit_` 未清零 → 首帧直接亮一大段再回落；
3. 没有“数据新鲜度”判断 → TTS/无麦期间旧值被当成实时值。

修正：进入模式清零、空闲监听、`600ms` 无数据即衰减到 0（见上）。
**方向按实物纠正（POV-09 追加）**：灯珠数据入口在近端/下端（LED0），点亮改为**物理近端先亮**、随音量向远端增长。

- 自相关：1024 点、去直流、lag 16–200（对应 1000–80Hz），归一化峰值阈值 0.3；
  连续 2 帧置信才更新，否则视为无声；`f = 16000 / lag`。
- 平滑：上升快（0.5）、回落慢（0.12），无声时衰减到 0 **熄灭**。
- 更新节流：音量 20ms、音高 80ms；在主扫描任务里做，算力可忽略（约 2.4M MAC/s）。
- 渲染：`iy < lit` 的点亮；solid 色模式用主色，rainbow 模式沿灯带取色相。

### 状态字段

`get_status` 增 `sound_source / sound_level / sound_pitch_hz / sound_lit`。

### 工具

| 工具 | 参数 | 返回 |
|------|------|------|
| `self.pov.set_sound` | `source` -1不变/0音量/1音高；`gain` -1不变/50–300 | bool |

## 2. 模式 10：双向流星（`flow`）

- 两头各一颗彗星头，**对称地向中间平滑滑动**，到尾迹渐隐后循环。
- `周期 2200ms`；`head = (rows/2) × triangle(now/period)`（0→1→0），两路 `head` 与 `rows-1-head`。
- 尾迹 10 颗，亮度按距离线性衰减；用 float 位置做亚像素渐变，避免台阶。
- 颜色：rainbow → 色相随时间旋转 + 沿距离偏移；solid → 主色。

## 3. 模式 11：星光闪烁（`sparkle`）

- 固定 16 颗“星”，位置由 hash 决定（不随列变化）。
- 每颗星按各自周期 `600+120×k ms` 做 `sin³` 亮度脉冲，错相闪烁。
- 颜色按星号取彩虹色环；亮度走统一 `ScaleByte`（受亮度档限制）。

## 4. 参数

| 宏 | 默认 | 说明 |
|----|------|------|
| `DEEP_DOG_POV_FLOW_PERIOD_MS` | 2200 | 双向流星一个来回 |
| `DEEP_DOG_POV_FLOW_TRAIL` | 10 | 尾迹长度（灯珠数） |
| `DEEP_DOG_POV_SPARKLE_COUNT` | 16 | 星点数量 |
| `DEEP_DOG_POV_SOUND_PITCH_MIN_HZ` | 80 | 音高下限 |
| `DEEP_DOG_POV_SOUND_PITCH_MAX_HZ` | 1000 | 音高上限 |
| `DEEP_DOG_POV_SOUND_PITCH_MIN_CONF` | 30 | 归一化峰值阈值（×100） |

## 5. 验收

- [ ] 安静时 `sound` 模式全灭；说话/唱歌时灯条从**近端（LED0/下端）向远端**随音量增长、停止后回落熄灭
- [ ] `set_sound(source=1)` 后音高越高灯越多，低音明显少
- [ ] `flow` 两头向中间对称滑动、尾迹平滑无台阶
- [ ] `sparkle` 随机星点错相闪烁，不刺眼
- [ ] 三种新模式都不受挥动触发影响（连续输出）
- [ ] 播放 TTS 时静音属预期（无麦克风输入）
