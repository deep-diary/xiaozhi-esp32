# POV-06 · 教学模式（猜单词 / 英文跟读）

| 项 | 内容 |
|----|------|
| 路线图 ID | POV-06 |
| 状态 | 本轮实施 |
| 依赖 | [POV-02](./POV-02-render-modes.md) · [POV-03](./POV-03-control-mcp.md) · [POV-04](./POV-04-font-icon-bitmap.md) |

> 目标：面向幼儿园大班/小学低年级的英语启蒙，用摇摇棒当“会亮的小黑板”。
> **边界**：棒子只能显示 ASCII（8×16 字库，`pov_font`），中文无法上屏；中文答案与讲解由云端语音给出。

## 1. 模式 5：猜单词（`words`）

### 流程

1. AI 调 `self.pov.word_start`，设备随机抽一个入门词，棒子显示**英文单词**（≤8 字母，居中、默认远端）。
2. AI 只问“棒子上这个英文单词是什么意思？用中文回答”，**不得提前说出中文**（`meaning` 仅用于判分）。
3. 学生回答后 AI 判定语义（近义即可），调用 `self.pov.word_answer(correct=true/false)`。
4. 设备反馈：
   - 答对：全条绿色闪 1.2s + 星形；`result=next`，自动换下一词；
   - 答错（未满 3 次）：全条红色闪 0.4s；`result=retry`，保留同词；
   - 连错 3 次：全条红色慢闪 2s；`result=reveal`，AI 说出中文 + 一句记忆联想/例句，然后调用 `self.pov.word_next` 换词。
5. 学生说“不玩了/结束” → `self.pov.word_stop`。

### 词库

- `pov/pov_words.h`，30 个词，全部 ≤8 个 A-Z 字母（保证一屏放下）。
- 例：`CAT/猫`、`DOG/狗`、`APPLE/苹果`、`BANANA/香蕉`、`ORANGE/橙子`、`GREEN/绿色`、`BOOK/书`、`SUN/太阳`、`MOON/月亮`、`STAR/星星`……
- 抽词：随机且短期不重复（记录已用集合，用尽后重置）。

### 状态机

| 状态 | 触发 | 变化 |
|------|------|------|
| `IDLE` | `word_start` | 抽词、`round=1`、`score=0`、`streak=0` → `ASKING` |
| `ASKING` | `word_answer(true)` | `score++`、`round++`、抽新词 → `ASKING`（`result=next`） |
| `ASKING` | `word_answer(false)` 且 `streak<3` | `streak++`，同词（`result=retry`） |
| `ASKING` | `word_answer(false)` 且 `streak==3` | `revealed=true`（`result=reveal`） |
| `REVEALED` | `word_next` / 任意 `word_answer` | 换词、`streak=0`、`revealed=false` → `ASKING` |
| 任意 | `word_stop` | → `IDLE` |

### 工具

| 工具 | 参数 | 返回 |
|------|------|------|
| `self.pov.word_start` | — | `{active,round,score,streak,word,meaning}` |
| `self.pov.word_answer` | `correct` bool | `{result:"next/retry/reveal",round,score,streak,word,meaning,revealed}` |
| `self.pov.word_next` | — | 同上（换词） |
| `self.pov.word_status` | — | `{active,round,score,streak,word,revealed}`（未 reveal 时**不含** `meaning`） |
| `self.pov.word_stop` | — | bool |

## 2. 模式 6：英文跟读显示（`speak`）

- 用途：学生说英语 → 云端 ASR 得到文本 → AI 调 `self.pov.show_words(text=…)`，棒子**分页循环显示**。
- 分页：每页 `min(8, columns/8)` 个字符，优先按空格断词，超长单词硬切；默认每页 1.2s。
- 判分反馈：AI 调 `self.pov.show_judge(ok=true/false)`，棒子显示内置图标 **✓（check）/ ✗（cross）** 1.5s，然后回到原模式。
- **发音准确度由云端判定**（ASR 文本相似度 + 模型判断）；设备只负责显示与对/错反馈，不做本地评分。

### 工具

| 工具 | 参数 | 返回 |
|------|------|------|
| `self.pov.show_words` | `text` string；`page_ms` 400–5000（默认 1200） | `{"pages":N,"page_ms":M}` |
| `self.pov.show_judge` | `ok` bool | bool |
| `self.pov.show_icon` | `name`（新增 `check`/`cross`） | bool |

## 3. 云端 prompt（追加到 POV-03）

```text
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
```

## 4. 实现

| 文件 | 内容 |
|------|------|
| `pov/pov_words.h` | 词库常量 |
| `pov/pov_word_game.{h,cc}` | 纯逻辑状态机（无渲染依赖） |
| `pov/pov_engine.{h,cc}` | `kWords`/`kSpeak` 渲染、分页、`ShowWords/ShowJudge`、`prev_mode_` 恢复 |
| `pov/pov_icons.{h,cc}` | `check` / `cross` 32×32 图标 |
| `pov/pov_mcp.cc` | 7 个新工具 |

## 5. 验收

- [ ] `word_start` 返回的 `word` 在棒子上清晰可读（远端、居中）
- [ ] 答对：绿闪 + 自动换词；答错：红闪 + 同词；连错 3 次：`result=reveal` 且 AI 讲解
- [ ] `word_status` 未 reveal 时不泄露 `meaning`
- [ ] `show_words("HELLO WORLD")` 分页循环，`pages>=2`
- [ ] `show_judge(true/false)` 分别显示 ✓/✗，1.5s 后恢复原模式
- [ ] `show_icon("check")` / `show_icon("cross")` 返回 true
