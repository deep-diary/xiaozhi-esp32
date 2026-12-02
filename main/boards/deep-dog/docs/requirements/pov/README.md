# POV · 摇摇棒（视觉暂留）

> 板级新域：`main/boards/deep-dog/pov/`。用 GPI048 驱动 64 颗 WS2812，挥动时靠视觉暂留成像。
> 交付顺序以 [ROADMAP](../ROADMAP.md) 的 `POV-01/02/03` 为准；功能/用例编号见 [catalog](../catalog/FEATURES.md)。

| 项 | 内容 |
|----|------|
| 硬件 | 单条 64 珠 WS2812（160 珠/米，约 40cm），DIN=`GPIO48`；预留第二面 `GPIO38` |
| 编译剖面 | `DEEP_DOG_PROFILE_POV`（默认）：CAN/电机/视觉/人脸/手柄/旧灯带全部裁掉，38/48 归 POV |
| 扫描 | 固定列间隔时间扫描（2–20ms，默认 4ms）；列数 8–64（默认 64） |
| 模式 | 0 关闭 · 1 点成线 · 2 线成面 · 3 数字/字母 · 4 分秒时钟 · 5 猜单词 · 6 英文跟读 · 7 表情 · 8 画面/图标 · 9 识音亮灯 · 10 双向流星 · 11 星光闪烁 · 12 呼吸 · 13 跑马 · 14 全亮 · 15 消消乐 · 16 动感秀（教学 → 娱乐）；默认七彩流光 |
| 控制 | 语音 MCP `self.pov.*`（25 工具：云端 20 + 本地专用 5，见 [POV-03](./POV-03-control-mcp.md)）+ 板载 3 个触摸键；本轮无 MQTT 契约 |
| 主动播报 | 通关后 `WakeWordInvoke("pov_game:win")`，云端 prompt 负责夸奖与询问加速 |

## 文档

| 文件 | 内容 |
|------|------|
| [POV-01-overview-and-hardware.md](./POV-01-overview-and-hardware.md) | 目标/非目标、物理形态、方向约定、供电、剖面、内存 |
| [POV-02-render-modes.md](./POV-02-render-modes.md) | 画布/扫描/亮度/颜色（默认彩虹）；模式 0–16 规则（含消消乐状态机） |
| [POV-03-control-mcp.md](./POV-03-control-mcp.md) | MCP 工具字段表、触摸键、云端 prompt |
| [POV-04-font-icon-bitmap.md](./POV-04-font-icon-bitmap.md) | 8×16 字库、内置图标、64×64 hex 位图与错误码 |
| [POV-05-product-roadmap.md](./POV-05-product-roadmap.md) | 单条 → 双面/四条 → IMU 同步的产品三步 |
| [POV-06-teaching-modes.md](./POV-06-teaching-modes.md) | 猜单词、英文跟读分页显示、✓/✗ 判分反馈 |
| [POV-07-sound-and-ambient.md](./POV-07-sound-and-ambient.md) | 识音亮灯（音量/音高）、双向流星、星光闪烁 |
| [POV-08-timing-and-brightness.md](./POV-08-timing-and-brightness.md) | 正弦列时序、亮度上限（锂电）、128 列评估否决 |
| [POV-09-defaults-sound-and-show.md](./POV-09-defaults-sound-and-show.md) | 默认七彩流光、音量识音修正（空闲采样）、上一个模式、动感秀 12 效果 |

## 实现文件

`main/boards/deep-dog/pov/`：`pov_config.h` · `pov_font` · `pov_icons` · `pov_bitmap` · `pov_game` · `pov_words` · `pov_word_game` · `pov_engine` · `pov_mcp` · `pov_init`；
触摸应用在 `touch_btn/apps/touch_app_pov.*`。

## 状态

| 阶段 | 状态 |
|------|------|
| POV-01 单条 64 珠 + 10 模式 + MCP + 触摸 | 已落地（实物待验收） |
| POV-02 双面/双条（2 IO） | 待办 |
| POV-03 四条 + IMU 摆动同步 / 128 列 | 远期 |
