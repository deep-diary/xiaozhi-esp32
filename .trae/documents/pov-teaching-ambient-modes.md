# 摇摇棒：教学模式 + 氛围灯效 扩展实施计划

> 需求出处（先文档后代码，按仓库规则）：本计划第 4 节列出的 `docs/requirements/pov/*` 必须先落盘，再动实现。
> 现状基线：POV-01/02/03/04 已落地；模式枚举见 `main/boards/deep-dog/pov/pov_config.h`，MCP 见 `pov/pov_mcp.cc`。

## 1. 摘要（本次要交付的 7 件事）

| # | 需求 | 交付 |
|---|------|------|
| 1 | 默认音量 100 | 板级 ES8311 构造默认音量 20 → 100 |
| 2 | 消消乐 3 色 + 更慢 | 配色改红/绿/蓝；速度表改 6s/2.25s/1.2s/0.8s/0.6s（L1–L5） |
| 3 | 猜单词游戏 | 设备端词库 + `word_*` 工具；棒子显示英文，学生说中文；连错 3 次由 AI 讲解 |
| 4 | 英文跟读显示 | `show_words` 分页显示 + `speak` 模式；`show_judge(ok)` 显示 ✓/✗ |
| 5 | 识音亮灯 | 新 `sound` 模式：音量(RMS)→灯数；可切音高(自相关)→灯数；无声熄灭 |
| 6 | 氛围灯效 | 新 `flow`（两头向中间流星）+ `sparkle`（星光闪烁）两个独立模式 |
| 7 | 模式重排 + 下一模式 | 教学→娱乐重排；新增 MCP `next_mode` |

## 2. 现状分析（已核对）

- **模式枚举与解析**：`pov_config.h:11-23` `PovMode{kOff..kGame}` 共 11 个值；`pov_engine.cc` 的 `ModeNameOf/ParseMode/NextMode(611)`、`SetModeLocked/RebuildFrameLocked/UpdateContentLocked/RenderColumnLocked` 全部按枚举分支。
- **渲染模型**：`RenderColumnLocked(col, out)` 对每列算 64 像素；静态模式（solid/breathe/marquee/game）无视 `col`，由 `TaskLoop` 以 `interval_ms` 重复输出。新增的 sound/flow/sparkle 同属“无视 col”的静态渲染。
- **触发同步**：`NeedsTrigger()`（`pov_engine.cc:518`）目前只对 `text/clock/face/image` 生效；新增教学模式沿用该名单。
- **消消乐**：`pov_game.{h,cc}`，`StepMs()` 表在 `pov_game.cc:73-76`；颜色数宏 `pov_config.h:185-188`；渲染在 `pov_engine.cc:1204-1234`。
- **MCP**：`pov/pov_mcp.cc` 注册 14 个 `self.pov.*`；`Property` 仅支持 boolean/integer/string。
- **音频**：`AudioService::AudioInputTask`（`main/audio/audio_service.cc:227-280`）在 idle（唤醒词运行）时持续 `ReadAudioData(160 samples/10ms)`；没有对外暴露电平。`Application::GetAudioService()` 可用（`main/application.h:116`）。
- **构建**：板级源文件由 `main/CMakeLists.txt:898-908` 的 `GLOB_RECURSE` 收集；**新增 .cc 后必须 `idf.py reconfigure`**（见 LL-003）。
- **触摸**：`touch_btn/apps/touch_app_pov.cc` 键1短按 `NextMode()`，随枚举顺序自动变化。
- **电压/亮度**：亮度上限 `BRIGHTNESS_CAP=96`；新灯效必须乘同一亮度系数（在 `RenderColumnLocked` 出口统一 `ScaleByte`）。

## 3. 关键决策（已与用户确认 + 细化）

1. **球速**：L1=6000ms、L2=2250ms（默认）、L3=1200ms、L4=800ms、L5=600ms（每格耗时）。发射体保持 60ms/2 格。
2. **游戏配色**：只保留红/绿/蓝（`DEEP_DOG_POV_GAME_COLOR_COUNT=3`）；青/黄/紫/橙不再是游戏色（`game_shoot` 传这些返回 `E_COLOR`）。
3. **识音亮灯**：两种都做、可切换，默认音量；音高用**自相关**（不引入 esp-dsp），80–1000Hz。
4. **氛围灯**：`flow`、`sparkle` 各自独立模式。
5. **猜单词**：棒子只能显示 ASCII（8×16 字库），所以**出英文、学生说中文**；中文答案由 AI 语音给出，棒子只做对/错反馈。
6. **英文“换行”**：POV 没有纵向多行空间，用**分页**替代（每页 `columns/8` 个字符，默认 1.2s 翻页）。
7. **模式顺序**：教学在前、娱乐在后（见 5.3 表）；`mode_index` 数值会变，但 `set_mode` 字符串不变。
8. **音量**：`esp_sparkbot_board.cc` 构造里 20 → 100（同时写 NVS）。

## 4. 需求文档改动（第 1 步，先落盘）

| 文件 | 动作 | 要点 |
|------|------|------|
| `docs/requirements/pov/POV-06-teaching-modes.md` | **新建** | 猜单词（词库/状态机/工具/云端 prompt/连错3次讲解）、英文跟读分页显示、✓/✗ 反馈；验收清单 |
| `docs/requirements/pov/POV-07-sound-and-ambient.md` | **新建** | 识音亮灯（音量/音高算法、平滑、无声熄灭、仅 idle 有麦克风）、`flow`/`sparkle` 参数与观感；验收清单 |
| `docs/requirements/pov/POV-02-render-modes.md` | 更新 | 模式表重排 + 新增 4 个模式；消消乐改 3 色与新速度表；触发适用模式名单加 words/speak |
| `docs/requirements/pov/POV-03-control-mcp.md` | 更新 | 工具表 14 → 22；新增 `next_mode/show_words/show_judge/word_*/set_sound`；云端 prompt 增补猜单词/跟读 |
| `docs/requirements/pov/POV-04-font-icon-bitmap.md` | 更新 | 新增 `check`/`cross` 图标；说明词库只用 A-Z |
| `docs/requirements/pov/README.md` | 更新 | 模式列表、工具数、文档索引 POV-06/07 |
| `docs/requirements/ROADMAP.md` | 更新 | 新增 POV-06 / POV-07 行（本轮） |
| `docs/requirements/catalog/FEATURES.md` | 更新 | 新增 F1475–F1486（见 7 节） |
| `docs/requirements/catalog/TESTS.md` | 更新 | 新增 TC1475–TC1480；TC1450/1462/1463 断言调整 |
| `docs/FEATURE_FLAGS.md` | 更新 | 说明新模式、声控依赖 `AudioService`、游戏 3 色/新速度 |

## 5. 代码改动（逐文件）

### 5.1 默认音量 100

- `main/boards/deep-dog/esp_sparkbot_board.cc:229-232`：`output_volume_ = 20; settings.SetInt("output_volume", 20);` → `100`。
- 说明：构造里写 NVS 会覆盖上一次运行时的音量；与现有行为一致，只改数值。

### 5.2 消消乐：3 色 + 新速度

- `pov/pov_config.h`：`DEEP_DOG_POV_GAME_COLOR_COUNT` 6 → **3**（前 3 个即 红/绿/蓝；`kPovColors` 顺序不动）。
- `pov/pov_game.cc:73-76`：`kMs[5] = {6000, 2250, 1200, 800, 600};`
- `pov/pov_game.h`：新增 `int StepMsValue() const { return StepMs(); }`（供状态 JSON 与测试断言）。
- `pov/pov_engine.cc` `AddGameToJson`：新增 `"step_ms": g.StepMsValue()`。
- `pov_mcp.cc`：`game_shoot`/`game_start` 描述改“红/绿/蓝”。
- 注意：球变慢后，`TC1463`（speed=3 → 1200ms/格）发射体约 1.9s 命中，仍在 4s 轮询窗口内；`TC1474` 用 speed=5 更快，无需改等待。

### 5.3 模式重排 + `next_mode`

`pov_config.h` 枚举改为（**教学 → 娱乐**）：

| 值 | 名称（MCP 字符串） | 说明 |
|----|------|------|
| 0 | `off` | 全灭 |
| 1 | `dot` | 点成线 |
| 2 | `surface` | 线成面 |
| 3 | `text` | 字母/数字 |
| 4 | `clock` | 分秒时钟 |
| 5 | `words` | **猜单词（新）** |
| 6 | `speak` | **英文跟读显示（新）** |
| 7 | `face` | 表情 |
| 8 | `image` | 图标/位图 |
| 9 | `sound` | **识音亮灯（新）** |
| 10 | `flow` | **双向流星（新）** |
| 11 | `sparkle` | **星光闪烁（新）** |
| 12 | `breathe` | 呼吸 |
| 13 | `marquee` | 跑马 |
| 14 | `solid` | 全亮 |
| 15 | `game` | 消消乐 |

需要同步修改：`ModeNameOf`、`ParseMode`（加 `word/words`、`speak/read`、`sound/vu`、`flow/comet`、`sparkle/twinkle`）、`NextMode` 上界（仍是 `kGame`）、`NeedsTrigger`（`text/clock/words/speak/face/image`）、`pov_mcp.cc` `set_mode` 描述、`README.md` 模式列表。

新增 MCP 工具：

```text
self.pov.next_mode  ()  ->  JSON {"mode":"clock","index":4}
描述：切到下一个模式（教学模式→娱乐模式顺序循环），无需参数。
```

### 5.4 猜单词（新文件 `pov/pov_words.h` + `pov/pov_word_game.{h,cc}`）

**词库（30 词，全部 ≤8 字母，纯 A-Z）** 放 `pov/pov_words.h`：

```cpp
struct PovWord { const char* en; const char* zh; };
inline constexpr PovWord kPovWordBank[] = {
  {"CAT","猫"},{"DOG","狗"},{"PIG","猪"},{"COW","奶牛"},{"BIRD","鸟"},
  {"FISH","鱼"},{"BEAR","熊"},{"LION","狮子"},{"DUCK","鸭子"},{"FROG","青蛙"},
  {"MILK","牛奶"},{"CAKE","蛋糕"},{"RICE","米饭"},{"EGG","鸡蛋"},{"BREAD","面包"},
  {"APPLE","苹果"},{"PEAR","梨"},{"GRAPE","葡萄"},{"LEMON","柠檬"},{"BANANA","香蕉"},
  {"ORANGE","橙子"},{"RED","红色"},{"BLUE","蓝色"},{"GREEN","绿色"},{"BOOK","书"},
  {"PEN","钢笔"},{"BAG","书包"},{"SUN","太阳"},{"MOON","月亮"},{"STAR","星星"},
};
```

**状态机 `PovWordGame`**（与 `PovGame` 同风格，纯逻辑、无渲染依赖）：

- 成员：`active_`、`round_`、`score_`、`streak_wrong_`、`index_`、`revealed_`、`total_`、`used_mask_`（避免短期重复）。
- `Start(now)`：随机抽 1 词，round=1，score=0，streak=0。
- `Answer(bool correct)`：正确 → score++、round++、抽下一词、`result="next"`；错误 → streak++，若 streak<3 → `result="retry"`（保留同词），若 ≥3 → `result="reveal"`（保留同词并置 `revealed_=true`）；reveal 之后再次 `Answer`（任意）或 `Next()` 均换词并重置 streak。
- `Next()`：换下一词（用于讲解完继续）。
- `Word()/Meaning()/Round()/Score()/Streak()/Revealed()`。

**引擎**：`PovEngine` 增 `PovWordGame word_game_` 与成员 `word_word_`（当前显示用字符串）、`word_flash_until_ms_`、`word_flash_ok_`；`RebuildFrameLocked` 在 `kWords` 分支用 `RenderText(word_word_)` 居中（≤8 字符，天然 1 页）。

**渲染反馈**：正确 → 1.2s 全条绿色闪烁 + 星形图标；错误 → 0.4s 红色闪一下；连错 3 次 → 2s 红色慢闪。颜色均在 `RenderColumnLocked` 的 `kWords` 分支按 `now` 判断，复用现有 win/lose 动画思路。

**MCP 工具**：

| 工具 | 参数 | 返回 |
|------|------|------|
| `self.pov.word_start` | — | JSON `{active:true, round:1, score:0, streak:0, word:"APPLE", meaning:"苹果"}` |
| `self.pov.word_answer` | `correct` bool | JSON `{result:"next"/"retry"/"reveal", round, score, streak, word, meaning, revealed}` |
| `self.pov.word_next` | — | 同上（换词，用于讲解后继续） |
| `self.pov.word_status` | — | JSON `{active, round, score, streak, word, revealed}` |
| `self.pov.word_stop` | — | bool |

> 安全约束：`word_status` 在 `revealed=false` 时**不返回 meaning**（防止 AI 提前泄露）；`word_start`/`word_answer` 返回是给 AI 判分用，AI prompt 明确“不得先说出中文”。

**云端 prompt（追加到 POV-03）**：

```text
【猜单词】用户说“玩猜单词/猜单词游戏”：
1. 调 self.pov.word_start，拿到 word 和 meaning（meaning 只用于你自己判分，绝不能提前说出）。
2. 只问学生：“棒子上这个英文单词是什么意思？用中文回答。”不要拼读答案。
3. 学生回答后判定语义是否正确（近义即可），调用 self.pov.word_answer(correct=true/false)。
4. result=retry：鼓励再想一次，不要给答案；result=reveal：说出中文意思 + 一句帮助记忆的联想/例句，
   然后调用 self.pov.word_next 继续下一词。
5. result=next：简短夸奖（“答对啦！”）并继续第 2 步。整局不要主动报分数，除非学生问。
```

### 5.5 英文跟读显示（`speak` 模式 + `show_words` / `show_judge`）

- `PovEngine::ShowWords(text, page_ms)`：
  - 把输入拆分为“每页 ≤ `min(8, cols/8)` 个字符”的块（优先按空格断词，超长单词硬切）；
  - 保存 `std::vector<std::string> speak_pages_`、`speak_page_ms_`、`speak_page_start_ms_`；
  - `mode_=kSpeak`，`RebuildFrameLocked` 渲染当前页；`UpdateContentLocked` 每 `page_ms` 翻页循环；
  - 返回 JSON `{"pages":N,"page_ms":M}`；空文本返回 false。
- `PovEngine::ShowJudge(bool ok)`：
  - 记录 `prev_mode_`，切 `kImage` + 内置图标 `check`/`cross`，`judge_until_ms_=now+1500`；到点自动回到 `prev_mode_`（`UpdateContentLocked` 里处理）。
- `pov/pov_icons.cc` 新增两个 32×32 程序化图标（绿勾 / 红叉，`pal_` 两色），`Known()` 增加别名 `check/ok/✓`、`cross/x/✗`。

**MCP 工具**：

| 工具 | 参数 | 返回 |
|------|------|------|
| `self.pov.show_words` | `text` string；`page_ms` 400–5000（可选，默认 1200） | JSON `{pages,page_ms}` |
| `self.pov.show_judge` | `ok` bool | bool |

**云端 prompt（追加）**：

```text
【英文跟读】用户说“跟读/我读单词/英文识别”：
1. 给出一个入门单词（≤8 字母，如 apple/banana），先示范读音。
2. 学生读完后，用 self.pov.show_words(text=学生实际说的英文或目标单词) 显示在棒子上；
   再根据相似度调用 self.pov.show_judge(ok=true/false)。
3. ok=false 时只纠正 1 个音（如 th / r / v），不要长篇说教；ok=true 时夸奖并换下一个词。
```

> 发音“准确度”由云端 ASR + 你（模型）判断；设备只负责显示与 ✓/✗ 反馈（POV-06 中明确边界）。

### 5.6 识音亮灯（`sound` 模式）

**AudioService（`main/audio/audio_service.{h,cc}`）** 只加三个轻量接口：

```cpp
int  GetInputLevel() const;                     // 0..100：最近 10ms 单声道 RMS
void EnableSampleTap(bool enable);              // 按需开 2048 点环形缓冲（4KB）
bool CopyRecentSamples(int16_t* dst, int n) const;  // 拷贝最近 n 个采样（n<=1024）
```

- 实现位置：`AudioInputTask` 中 `ReadAudioData` 成功、`Feed` 之前；双声道取左声道；RMS→0..100（`rms*100/32768`，再乘 4 并 clamp，保证正常说话能到 40–70）。
- `input_level_` 用 `std::atomic<int>`；环形缓冲加 `std::mutex`；**未调用 `EnableSampleTap(true)` 时不分配**（其它板卡零开销）。
- 不变更任何音频任务优先级（避免 LL-012 类回归）。

**POV 引擎**：

- 新增 `SetAudioService(AudioService*)`（`pov_init.cc` 里 `Application::GetInstance().GetAudioService()` 注入；头文件前置声明，.cc 内 include）。
- 新增 `SetSound(int source /*0=level 1=pitch*/, int gain /*50..300*/)` 与 `sound_source_`、`sound_gain_`、`sound_lit_`、`sound_level_`、`sound_pitch_hz_`、`sound_last_us_`。
- `TaskLoop` 每 ≥20ms 更新一次（与列输出解耦）：
  - `level`：`target = clamp(level * rows * gain/100 / 60, 0, rows)`；平滑 `lit += (target-lit) * (target>lit?0.5:0.12)`。
  - `pitch`：每 80ms `CopyRecentSamples(buf,1024)` → 去直流 → 自相关（lag 16–200）→ 取归一化峰值（阈值 0.3）→ `f=16000/lag`；`target = rows * log(f/80)/log(1000/80)`；峰值连续 2 帧置信才更新，否则 `target=0`；与 `lit` 同样平滑。
  - 进入/离开 `sound` 模式时 `EnableSampleTap(source==pitch)`。
- 渲染 `kSound`：`iy < sound_lit_` 点亮；颜色 = 当前主色（彩虹模式下按 `iy` 取色相，形成渐变条）。
- `StatusJson` 增 `sound_source / sound_level / sound_pitch_hz / sound_lit`（供测试与调试）。

**MCP 工具**：

```text
self.pov.set_sound(source, gain)
source: 0=音量 1=音高（-1 不变）；gain: 50..300（-1 不变）
```

### 5.7 氛围灯效（`flow` / `sparkle`）

- `flow`（两头向中间）：
  - 周期 `DEEP_DOG_POV_FLOW_PERIOD_MS=2200`；`half = rows/2`；
  - `head = half * triangle(now/period)`（triangle 0→1→0），两路 `head` 与 `rows-1-head`；
  - 尾迹 10 颗，亮度按距离线性衰减（用 float 位置做亚像素渐变，滑动平滑）；
  - 颜色：彩虹随时间旋转（`hue = now/12ms + dist*4`），solid 模式用主色。
- `sparkle`（星光闪烁）：
  - 固定 16 颗星，`pos_k = hash(k)%rows`；`phase = (now/(600+120*k) + hash2(k)) % 1`；
  - 亮度 `powf(sin(pi*phase), 3)`；颜色按 `k` 取彩虹色环 → 一闪一闪但不乱闪。
- 两者在 `RenderColumnLocked` 内**无视 col**，与 solid/breathe 同路径；亮度系数走出口 `ScaleByte`。
- 新宏：`DEEP_DOG_POV_FLOW_PERIOD_MS`、`DEEP_DOG_POV_FLOW_TRAIL`、`DEEP_DOG_POV_SPARKLE_COUNT`。

### 5.8 触摸键

保持现映射（键1短按 `NextMode` 自动按新顺序循环）。**不新增**触摸组合，避免与现有长按冲突。

## 6. 新 MCP 契约总表（14 → 22）

| 工具 | 参数 | 返回 |
|------|------|------|
| `self.pov.next_mode` | — | `{"mode","index"}` |
| `self.pov.show_words` | `text`, `page_ms?` | `{"pages","page_ms"}` |
| `self.pov.show_judge` | `ok` | bool |
| `self.pov.word_start` | — | `{active,round,score,streak,word,meaning}` |
| `self.pov.word_answer` | `correct` | `{result,round,score,streak,word,meaning?,revealed}` |
| `self.pov.word_next` | — | 同 `word_answer` |
| `self.pov.word_status` | — | `{active,round,score,streak,word,revealed}` |
| `self.pov.set_sound` | `source`, `gain` | bool |

`set_mode` 合法值追加 `words/speak/sound/flow/sparkle`。

## 7. 功能/用例编号

| F-ID | 功能点 | TC |
|------|--------|----|
| F1475 | 模式重排 + `next_mode` | TC1479 |
| F1476 | 消消乐 3 色 | TC1462/1463（改断言） |
| F1477 | 消消乐新速度表 | TC1464（加 `step_ms`） |
| F1478 | 猜单词状态机 + 词库 | TC1475 |
| F1479 | 英文跟读分页显示 | TC1476 |
| F1480 | ✓/✗ 判分反馈（check/cross 图标） | TC1477 |
| F1481 | 识音亮灯（音量/音高） | TC1478 |
| F1482 | 氛围 `flow` | 人工 + TC1480 |
| F1483 | 氛围 `sparkle` | 人工 + TC1480 |
| F1484 | 默认音量 100 | 人工（听感） |

新增/调整用例（`scripts/deep_dog/tests/cases/tc_pov.py`）：

- `TC1450`：`POV_TOOLS` 扩到 22 个。
- `TC1452`：模式列表加入 `words/speak/sound/flow/sparkle`。
- `TC1462/1463`：`colors` 断言长度 3；`game_shoot("青")` 必须 `E_COLOR`。
- `TC1464`：断言 `step_ms` == `{1:6000,2:2250,3:1200,4:800,5:600}`。
- `TC1475`：`word_start` → 连续 3 次 `word_answer(false)` 得到 `reveal` → `word_next` 换词。
- `TC1476`：`show_words("HELLO WORLD")` 返回 `pages>=2`；`get_status.mode=="speak"`。
- `TC1477`：`show_icon("check"/"cross")` true；`show_judge(ok=true)` true。
- `TC1478`：`set_sound(0/1)` true；`get_status` 含 `sound_*`；无声音时 `sound_lit==0`。
- `TC1479`：连续 `next_mode` 16 次能回到起点，且每次 `mode` 合法。
- `TC1480`：`set_mode(flow/sparkle)` true 且回读。

## 8. 构建与验收步骤

1. 先按第 4 节改/建需求文档（docs-first）。
2. 改代码；新增 `.cc` 后执行 `idf.py reconfigure`（LL-003），再 `idf.py build`。
3. 烧录 `idf.py -p /dev/cu.usbmodem101 flash`，monitor 观察：
   - 启动无 `ESP_LOGE`/panic/task_wdt；
   - `pov` 初始化与 22 个工具注册；
   - 进入 `sound` 模式后 `sound_level` 随说话变化、静音归零。
4. 等 WS-MCP 8080 起来（约 35s），跑：
   `python scripts/deep_dog/tests/run.py --discover none --device-id 1051db847e88 --device-ip 192.168.3.84 --domain pov`
   期望 20 个用例全 PASS。
5. 人工验收（见下）。

## 9. 风险与回滚

| 风险 | 处理 |
|------|------|
| 模式重排导致旧 `mode_index` 语义变化 | 只用字符串名调用；文档/用例已同步 |
| 音高自相关在有伴奏/噪声时抖动 | 默认音量模式；音高模式加 2 帧置信 + 平滑；必要时提高阈值 |
| 麦克风仅在 idle（唤醒词运行）时喂数据，TTS 播放时无声 | 文档写明；播放时灯自然熄灭，属预期 |
| 新增 4KB 环形缓冲 | 仅 `EnableSampleTap(true)` 时分配（音高模式） |
| 球太慢（6s/格）显得无聊 | 速度档可现场 `game_set_speed` 调快；默认 2.25s |
| 新 `.cc` 不参与编译 | `idf.py reconfigure` |

## 10. 文件清单

**改**：`main/boards/deep-dog/esp_sparkbot_board.cc` · `pov/pov_config.h` · `pov/pov_engine.{h,cc}` · `pov/pov_mcp.cc` · `pov/pov_game.{h,cc}` · `pov/pov_icons.{h,cc}` · `pov/pov_init.cc` · `main/audio/audio_service.{h,cc}` · `scripts/deep_dog/tests/cases/tc_pov.py` · 第 4 节全部文档。

**新增**：`pov/pov_words.h` · `pov/pov_word_game.{h,cc}` · `docs/requirements/pov/POV-06-teaching-modes.md` · `docs/requirements/pov/POV-07-sound-and-ambient.md`。
