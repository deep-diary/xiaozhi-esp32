# LL-011 WS-MCP 要等激活后启动，且串口一开就复位

## 现象

- 烧录后立刻 `python scripts/deep_dog/tests/run.py --domain pov --device-ip <ip>`：
  `No route to host` / 8080 端口 CLOSED；稍后（约 40s）再跑又正常。
- 为了看日志打开 `/dev/cu.usbmodem*` 读串口，设备随后重启，IP/8080 又不可达。
- 串口日志关键字：
  - `Face/hub/MQTT/HTTP deferred until xiaozhi activation done`
  - `StateMachine: State: activating -> idle`
  - `post-activation: start heavy services`
  - `WS MCP on port 8080 path /ws`（约 boot 后 35s 才出现）

## 根因

1. deep-dog 默认 `DEEP_DOG_BOOT_DEFER_HEAVY_UNTIL_ACTIVATION=1`：WS-MCP / 板级 MQTT 在
   **小智激活完成后的 post-activation** 才启动；激活 + 内存守卫/重试使 8080 常要 30–40s 才监听。
2. 打开串口会经 DTR/RTS 触发 ESP32 自动复位（见 [LL-006](./LL-006-serial-open-resets-esp32.md)）；
   用 pyserial 读完就 `close()` 也可能再复位一次。

## 正确做法

- 烧录后先等 `WS MCP on port 8080`（或串口日志 35s 左右）再跑 WS-MCP 用例。
- **读串口与跑 WS 测试分开**：要边看日志边测时，用 pyserial 保持端口打开（测试期间不 close），
  或直接不看串口，避免复位干扰。
- 快速判断端口：`nc -z -G 2 <ip> 8080`；`arp -a | grep <设备 MAC>` 可确认 DHCP 后 IP 未变。
- POV 相关用例：`python scripts/deep_dog/tests/run.py --domain pov --discover none --device-ip <ip>`。

## 相关文件

- `main/boards/deep-dog/esp_sparkbot_board.cc`（`StartPostActivationServices` / `OnActivationComplete`）
- `main/boards/deep-dog/ws-mcp/`（8080 `/ws`）
- `scripts/deep_dog/tests/cases/tc_pov.py`
- `docs/ll/LL-006-serial-open-resets-esp32.md`
