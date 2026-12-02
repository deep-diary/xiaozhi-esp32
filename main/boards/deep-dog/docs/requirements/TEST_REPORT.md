# deep-dog 全盘功能测试报告（TEST_REPORT）

> 生成时间：2026-12-02 07:41:47
> 设备：`` · IP `192.168.3.84` · broker `10.99.79.54:1883` · root `deep-trace`
> 命令：`python run.py --domain pov --no-discover --device-ip 192.168.3.84 --ws-url ws://192.168.3.84:8080/ws`
> 失败根因与契约冲突分析见 [catalog/FINDINGS.md](./catalog/FINDINGS.md)，用例设计见 [catalog/TESTS.md](./catalog/TESTS.md)。

## 1. 总览

| 指标 | 值 |
|------|-----|
| 用例总数 | 23 |
| PASS | 23 |
| FAIL | 0 |
| SKIP | 0 |
| BLOCKED | 0 |
| ERROR | 0 |
| 通过率（PASS / 可执行） | 100.0% |

## 2. 分域结果

| domain | PASS | FAIL | SKIP | BLOCKED | ERROR |
|--------|------|------|------|---------|-------|
| pov | 23 | 0 | 0 | 0 | 0 |

## 3. 未通过明细（FAIL / ERROR）

无。

## 4. 阻塞（BLOCKED）

无。

## 5. 跳过（SKIP）

无。

## 6. 全量明细

| TC-ID | 功能点 | domain | 用例 | 通道 | 预期 | 状态 | 耗时(s) | 备注 |
|-------|--------|--------|------|------|------|------|---------|------|
| TC1450-pov-tools | F1450 | pov | POV 工具注册 | WS-MCP | tools/list 含 25 个 self.pov.* | PASS | 0.66 |  |
| TC1451-pov-timing | F1451 | pov | 时序与样式回读 | WS-MCP | set_timing/set_style 后 get_status 一致 | PASS | 0.68 |  |
| TC1452-pov-modes | F1452 | pov | 17 个模式切换 | WS-MCP | set_mode 全部返回 true 且回读 | PASS | 1.11 |  |
| TC1454-pov-text | F1454 | pov | 文字显示 | WS-MCP | show_text(ABC) 返回 true | PASS | 0.80 |  |
| TC1457-pov-icon | F1457 | pov | 内置图标 | WS-MCP | 已知图标 true，未知名 false | PASS | 0.59 |  |
| TC1458-pov-bitmap | F1458 | pov | 64x64 位图校验 | WS-MCP | 合法 1024 hex true；短数据返回 E_BITMAP_LEN | PASS | 0.55 |  |
| TC1462-pov-game-start | F1462 | pov | 消消乐开局 | WS-MCP | game_start 后 active=true；colors 为红/绿/蓝 3 色 | PASS | 0.60 |  |
| TC1463-pov-game-shoot | F1463 | pov | 发射与颜色校验 | WS-MCP | 红返回 fire/busy；青/橙返回 E_COLOR；last_result 更新 | PASS | 2.63 |  |
| TC1464-pov-game-speed | F1464 | pov | 速度档位 | WS-MCP | 1–5 档对应 step_ms 6000/2250/1200/800/600 | PASS | 1.30 |  |
| TC1472-pov-swing | F1472 | pov | 摆动方向识别配置 | WS-MCP | set_swing 生效；get_status 含 gyro/swing 字段 | PASS | 0.74 |  |
| TC1473-pov-trigger | F1473 | pov | 挥动触发同步配置 | WS-MCP | set_trigger 生效；get_status 含 trigger_* 字段 | PASS | 0.65 |  |
| TC1474-pov-projectile | F1474 | pov | 发射体飞行与命中 | WS-MCP | shot.active 先 true，命中后 false 且 last_result 更新 | PASS | 2.51 |  |
| TC1475-pov-word-game | F1478 | pov | 猜单词状态机 | WS-MCP | start→连错3次 reveal→next 换词；未揭示不泄露 meaning | PASS | 0.70 |  |
| TC1476-pov-speak | F1479 | pov | 英文跟读分页 | WS-MCP | show_words 多页；get_status.mode==speak | PASS | 0.52 |  |
| TC1477-pov-judge | F1480 | pov | 判分反馈 | WS-MCP | check/cross 图标可用；show_judge 返回 true | PASS | 0.66 |  |
| TC1478-pov-sound | F1481 | pov | 识音亮灯配置 | WS-MCP | set_sound 切换源；get_status 含 sound_*；静音 sound_lit=0 | PASS | 2.17 |  |
| TC1479-pov-next-mode | F1475 | pov | 下一模式 | WS-MCP | 连续 next_mode 17 次回到起点 | PASS | 1.10 |  |
| TC1480-pov-ambient | F1482 | pov | 氛围灯模式 | WS-MCP | set_mode(flow/sparkle) 生效且回读 | PASS | 0.78 |  |
| TC1481-pov-brightness-cap | F1485 | pov | 亮度上限 | WS-MCP | set_style(cap) 后 brightness_cap/brightness 同步；恢复默认 96 | PASS | 0.63 |  |
| TC1482-pov-scan-profile | F1486 | pov | 正弦列时序 | WS-MCP | profile=0 三处时长相等；profile=1 中间列短于两端 | PASS | 0.74 |  |
| TC1483-pov-prev-mode | F1489 | pov | 上一个模式 | WS-MCP | prev_mode 与 next_mode 互为逆操作；0↔16 回绕 | PASS | 1.20 |  |
| TC1484-pov-show | F1490 | pov | 动感秀 | WS-MCP | show 回读；show_effect∈0..11；set_show(3) 固定、-1 恢复轮换 | PASS | 0.84 |  |
| TC1485-pov-default-rainbow | F1487 | pov | 默认七彩流光 | WS-MCP | set_style(color_name=彩虹) 后 color_mode=rainbow，单色可切回 | PASS | 0.61 |  |
