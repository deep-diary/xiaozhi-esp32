# pov · 摇摇棒（视觉暂留）

## 分层

```text
pov_init             ← 板级入口：创建引擎、设置通关播报回调
    ↑
pov_mcp              ← self.pov.*（14 工具）→ 引擎
touch_app_pov        ← 3 个触摸键 → 引擎
    ↑
pov_engine           ← 模式状态机 + 精确列扫描任务 + 亮度/颜色
    ├── pov_font     ← 8×16 字库
    ├── pov_icons    ← 程序化彩色图标/表情
    ├── pov_bitmap   ← 64×64 hex 位图解码
    ├── pov_game     ← 彩球消消乐状态机
    └── CircularStrip（公共 main/led/ 驱动，每面一个实例）
```

## 硬件 / 剖面

- `DEEP_DOG_PROFILE_POV`（默认）：GPIO48 = DIN、64 珠；GPIO38 预留第二面。
- 详见 [FEATURE_FLAGS.md](../FEATURE_FLAGS.md) 的「摇摇棒（POV）」与
  [docs/requirements/pov](../../docs/requirements/pov/README.md)。

## 文件

| 文件 | 说明 |
|------|------|
| `pov_config.h` | 模块参数（rows/cols/间隔/亮度上限/布局/游戏） |
| `pov_font.*` | 8×16 点阵字库 + 文本排版 |
| `pov_icons.*` | 64×64 程序化彩色图标 / 4 个表情 / 胜利烟花 |
| `pov_bitmap.*` | 64×64 单色 hex 位图校验与解码 |
| `pov_game.*` | 消消乐状态机（与渲染解耦） |
| `pov_engine.*` | 扫描任务 + 模式 1–10 + 参数/亮度/彩虹 |
| `pov_mcp.*` | `self.pov.*` MCP 工具 |
| `pov_init.*` | `DeepDogPovInit()` / `DeepDogPovGetEngine()` |

## 注意

- 不复用 `led/` 的设备状态灯控制层；`CircularStrip::SetBrightness` 会触发设备灯效，POV **不调用**，自行缩放像素。
- 列间隔下限 2ms（64 珠刷新 ≈1.9ms）；`CONFIG_FREERTOS_HZ=100`，短延时用 `esp_rom_delay_us` 忙等。
