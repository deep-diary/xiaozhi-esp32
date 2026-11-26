# deep-dog 全盘功能测试报告（TEST_REPORT）

> 生成时间：2026-11-26 22:40:06
> 设备：`1051db847e88` · IP `192.168.3.84` · broker `10.99.79.54:1883` · root `deep-trace`
> 命令：`python run.py --discover none --device-id 1051db847e88 --device-ip 192.168.3.84 --domain pov`
> 失败根因与契约冲突分析见 [catalog/FINDINGS.md](./catalog/FINDINGS.md)，用例设计见 [catalog/TESTS.md](./catalog/TESTS.md)。

## 1. 总览

| 指标 | 值 |
|------|-----|
| 用例总数 | 12 |
| PASS | 12 |
| FAIL | 0 |
| SKIP | 0 |
| BLOCKED | 0 |
| ERROR | 0 |
| 通过率（PASS / 可执行） | 100.0% |

## 2. 分域结果

| domain | PASS | FAIL | SKIP | BLOCKED | ERROR |
|--------|------|------|------|---------|-------|
| pov | 12 | 0 | 0 | 0 | 0 |

## 3. 未通过明细（FAIL / ERROR）

无。

## 4. 阻塞（BLOCKED）

无。

## 5. 跳过（SKIP）

无。

## 6. 全量明细

| TC-ID | 功能点 | domain | 用例 | 通道 | 预期 | 状态 | 耗时(s) | 备注 |
|-------|--------|--------|------|------|------|------|---------|------|
| TC1450-pov-tools | F1450 | pov | POV 工具注册 | WS-MCP | tools/list 含 14 个 self.pov.* | PASS | 0.39 |  |
| TC1451-pov-timing | F1451 | pov | 时序与样式回读 | WS-MCP | set_timing/set_style 后 get_status 一致 | PASS | 0.64 |  |
| TC1452-pov-modes | F1452 | pov | 10 个模式切换 | WS-MCP | set_mode 全部返回 true 且回读 | PASS | 0.89 |  |
| TC1454-pov-text | F1454 | pov | 文字显示 | WS-MCP | show_text(ABC) 返回 true | PASS | 0.62 |  |
| TC1457-pov-icon | F1457 | pov | 内置图标 | WS-MCP | 已知图标 true，未知名 false | PASS | 0.64 |  |
| TC1458-pov-bitmap | F1458 | pov | 64x64 位图校验 | WS-MCP | 合法 1024 hex true；短数据返回 E_BITMAP_LEN | PASS | 0.47 |  |
| TC1462-pov-game-start | F1462 | pov | 消消乐开局 | WS-MCP | game_start 后 active=true | PASS | 0.46 |  |
| TC1463-pov-game-shoot | F1463 | pov | 发射与颜色校验 | WS-MCP | 合法颜色返回 fire/busy；非法颜色 error；last_result 更新 | PASS | 2.47 |  |
| TC1464-pov-game-speed | F1464 | pov | 速度档位 | WS-MCP | game_set_speed(5) 后回读 5 | PASS | 0.55 |  |
| TC1472-pov-swing | F1472 | pov | 摆动方向识别配置 | WS-MCP | set_swing 生效；get_status 含 gyro/swing 字段 | PASS | 0.53 |  |
| TC1473-pov-trigger | F1473 | pov | 挥动触发同步配置 | WS-MCP | set_trigger 生效；get_status 含 trigger_* 字段 | PASS | 0.55 |  |
| TC1474-pov-projectile | F1474 | pov | 发射体飞行与命中 | WS-MCP | shot.active 先 true，命中后 false 且 last_result 更新 | PASS | 2.38 |  |
