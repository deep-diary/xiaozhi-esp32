# POV-03 · 控制（MCP / 触摸 / 语音播报）

| 项 | 内容 |
|----|------|
| 路线图 ID | POV-01 |
| 状态 | 已落地（实物待验收） |
| 依赖 | [POV-01](./POV-01-overview-and-hardware.md) · [POV-02](./POV-02-render-modes.md) |

## MCP 工具（`self.pov.*`）

所有工具由 `pov/pov_mcp.cc` 注册；参数校验失败返回 `false` 或错误码字符串，不崩溃。

| 工具 | 参数 | 返回 | 说明 |
|------|------|------|------|
| `self.pov.get_status` | — | JSON | 当前模式/颜色/亮度/列数/间隔/行偏移/翻转/带宽/面数 `surfaces`/游戏状态；`gyro_x/y/z`、`swing_*`、`trigger_*`、`half_period_ms`、`sound_source/level/pitch_hz/lit` |
| `self.pov.set_mode` | `mode` string | bool | `off/dot/surface/text/clock/words/speak/face/image/sound/flow/sparkle/breathe/marquee/solid/game` |
| `self.pov.next_mode` | — | JSON | 切到下一个模式（教学→娱乐顺序循环）：`{"mode","index"}` |
| `self.pov.set_style` | `r,g,b` int 0–255（可选）；`level` int 0–8（可选）；`color_name` string（可选） | bool | RGB 与亮度；`color_name` 支持 rainbow |
| `self.pov.set_timing` | `columns` 8–64；`interval_ms` 2–20 | bool | 列数与列间隔 |
| `self.pov.configure` | `row_offset` -1..48；`flip_rows`/`flip_cols` -1不变 0否 1是；`band_len` -1..64 | bool | 现场校正与线宽 |
| `self.pov.set_swing` | `axis` -1不变 0自动 1=x 2=y 3=z；`invert`/`enable` -1不变 0否 1是 | bool | IMU 摆动方向镜像 |
| `self.pov.set_trigger` | `enable` -1不变 0关 1开；`axis` 同上；`min_dps` -1不变 10–200 | bool | 挥动触发同步（text/clock/words/speak/face/image 生效） |
| `self.pov.set_sound` | `source` -1不变 0音量 1音高；`gain` -1不变 50–300 | bool | 识音亮灯映射（见 [POV-07](./POV-07-sound-and-ambient.md)） |
| `self.pov.show_text` | `text` string | bool | 1–8 字符，自动大写 |
| `self.pov.show_words` | `text` string；`page_ms` 400–5000（可选，默认 1200） | JSON `{pages,page_ms}` | 英文跟读：按页循环显示（见 [POV-06](./POV-06-teaching-modes.md)） |
| `self.pov.show_judge` | `ok` bool | bool | 显示 ✓/✗ 1.5s 后恢复原模式 |
| `self.pov.show_icon` | `name` string | bool | 内置彩色图标（含 `check`/`cross`），中英文别名 |
| `self.pov.show_bitmap` | `data` string | bool/string | 1024 hex（64×64×1bit），失败返回 `E_BITMAP_*` |
| `self.pov.word_start` | — | JSON | 开一局猜单词：`{active,round,score,streak,word,meaning}` |
| `self.pov.word_answer` | `correct` bool | JSON | `{result:"next/retry/reveal",round,score,streak,word,meaning,revealed}` |
| `self.pov.word_next` | — | JSON | 讲解完换下一词（同 `word_answer` 结构） |
| `self.pov.word_status` | — | JSON | `{active,round,score,streak,word,revealed}`；未 reveal 不返回 `meaning` |
| `self.pov.word_stop` | — | bool | 结束猜单词 |
| `self.pov.game_start` | `total` 5–25（默认 25）；`speed` 1–5（默认 2） | JSON `{"game":{…}}` | 开新一局 |
| `self.pov.game_shoot` | `color` string | JSON | 发射同色球，立即返回：`result=fire/busy/won/lost/inactive`、`cleared/total/left` |
| `self.pov.game_set_speed` | `level` 1–5 | bool | 调速度档（6000/2250/1200/800/600ms 每格） |
| `self.pov.game_status` | — | JSON | `active/won/lost/cleared/total/speed/step_ms/nearest_row/colors`、`shot`、`last_result` |

### 颜色名称

| 中文 | 英文 | RGB |
|------|------|-----|
| 红 | red | 255,0,0 |
| 绿 | green | 0,255,0 |
| 蓝 | blue | 0,80,255 |
| 黄 | yellow | 255,200,0 |
| 紫 | purple | 160,0,255 |
| 青 | cyan | 0,220,255 |
| 橙 | orange | 255,110,0 |
| 粉 | pink | 255,80,160 |
| 白 | white | 255,255,255 |
| 彩虹 | rainbow | 动态色相：挥动类沿列取色；静态类缓慢旋转 + 沿线渐变 + 亮度起伏 |

### 工具描述建议（便于语音路由）

- `set_mode`：`切换摇摇棒模式（点成线/线成面/字母数字/时钟/猜单词/英文跟读/表情/画面/识音亮灯/双向流星/星光闪烁/呼吸/跑马/全亮/消消乐）`
- `next_mode`：`切到下一个模式（教学→娱乐顺序循环）`
- `game_shoot`：`发射一颗同色彩球打最近的一颗球（会飞过去），参数是颜色（红/绿/蓝）；立即返回`
- `show_text`：`显示一段大写字母/数字（最多8个字符）`
- `show_words`：`把一段英文按页循环显示在棒子上（每页最多8个字符）`
- `word_start`：`开始一局猜单词，返回英文单词与中文意思（中文只用于判分）`
- `show_icon`：`显示内置图案（花/心/星/太阳/彩虹/鱼/笑脸/爪印/奖杯/对勾/叉号）`

## 触摸键（断网可用）

| 键 | 短按 | 长按（1s） |
|----|------|-----------|
| 1 | 下一个模式（0→15 循环，教学→娱乐） | 亮度等级 +1（2→6 循环） |
| 2 | 下一个颜色（含彩虹） | 开/停消消乐（25 球，速度 2） |
| 3 | 列间隔档位循环 `2/3/4/6/8/12ms` | 翻转 `flip_rows` |

> 事件来自已有 `TouchAppDispatcher`；POV 接口内部加锁，可与 MCP 并发。

## 语音播报契约（通关）

复用 `P02` 的主动唤醒机制：设备 `SendWakeWordDetected` 的 `text` 为：

```text
pov_game:win
```

### 云端 prompt（粘贴到小智/自建服）

```text
当 listen.detect.text 以 pov_game: 开头（或 kind=pov_game）时：
1. 先调用 self.pov.game_status 读取战况（cleared/total/speed/won）。
2. 若 won=true：用 6 岁小朋友能懂的话夸奖，例如
   “哇！你把 25 颗彩球都消灭啦，太厉害啦！要不要再来一局更快的？”
   然后询问是否加速。
3. 用户同意加速：调用 self.pov.game_set_speed（当前 speed+1，最高 5），
   再调用 self.pov.game_start(total=25, speed=新档位)。
4. 【游戏进行中（game.active=true）】用户说“发射红色/蓝色/绿色/红色…”或只说出颜色：
   只调用 self.pov.game_shoot(color=颜色)，不要输出任何文字、不要解释、不要报颜色、
   不要安慰——本轮回复必须为空（不要说话）。game_shoot 返回 fire/busy 时同样不要说话。
   命中结果由 game_status 的 last_result 反映（clear/stack/miss），不要主动播报。
5. 用户问“战况/还剩几个/加速”或通关时，才正常语音回答。

【猜单词】用户说“玩猜单词/猜单词游戏”：
1. 调 self.pov.word_start，拿到 word 和 meaning（meaning 只用于你自己判分，绝不能提前说出）。
2. 只问学生：“棒子上这个英文单词是什么意思？用中文回答。”不要拼读答案。
3. 学生回答后判定语义是否正确（近义即可），调用 self.pov.word_answer(correct=true/false)。
4. result=retry：鼓励再想一次，不要给答案；result=reveal：说出中文意思 + 一句帮助记忆的联想/例句，
   然后调用 self.pov.word_next 继续下一词。
5. result=next：简短夸奖（“答对啦！”）并继续第 2 步。整局不要主动报分数，除非学生问。

【英文跟读】用户说“跟读/我读单词/英文识别”：
1. 给出一个入门单词（≤8 字母），先示范读音。
2. 学生读完后，用 self.pov.show_words(text=学生说的英文或目标单词) 显示在棒子上；
   再根据相似度调用 self.pov.show_judge(ok=true/false)。
3. ok=false 只纠正 1 个音（th/r/v 等），ok=true 夸奖并换下一个词。

【模式切换】用户说“下一个模式/换一个玩法”：调用 self.pov.next_mode，并用一句话说出新模式名字。
```

### 兜底

- 若设备非 idle，`WakeWordInvoke` 不触发；云端仍可在下一次对话通过 `game_status` 得知 `won=true`。
- 本地同时播放 3s 全条彩虹庆祝，保证无声环境也能看到反馈；失败（球爬到近端）时本地红色闪烁 2s，不播报。

## 验收

- [ ] 23 个 `self.pov.*` 工具在 WS-MCP `tools/list` 可见
- [ ] `set_mode` 全模式回读正确；`next_mode` 按教学→娱乐顺序循环
- [ ] `set_style/set_timing/configure/set_trigger/set_sound` 生效
- [ ] `show_text/show_words/show_judge/show_icon/show_bitmap` 正常，非法位图返回错误码
- [ ] `word_start/answer/next/status/stop` 状态机符合 [POV-06](./POV-06-teaching-modes.md)
- [ ] 触摸 3 键短/长按符合上表
- [ ] 发射返回 `fire/busy`，命中结果在 `game_status.last_result` 可见；`step_ms` 与速度档一致
- [ ] 游戏中说颜色时云端不播报，问战况/通关时正常播报
- [ ] 通关后 `WakeWordInvoke("pov_game:win")` 日志出现，云端按 prompt 播报
