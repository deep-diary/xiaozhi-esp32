# 摇摇棒：亮度上限语音调节 + 列间时序正弦化（含 128 列评估）

> 需求出处（先文档后代码）：第 4 节列出的 `docs/requirements/pov/*` 必须先落盘，再改实现。
> 现状基线：POV-01～07 已落地；模式 16 个、MCP 23 工具、POV 域 18/18 PASS。

## 1. 摘要

| # | 需求 | 交付 |
|---|------|------|
| 1 | 亮度上限可语音调高 | `set_style` 增 `cap`（8–255，-1 不变）；默认仍 96；**运行时生效，不写 NVS** |
| 2 | 评估 128 列 | **不实现**，保持 64 列（评估见第 2 节，结论已与用户确认） |
| 3 | 列间隔改「中间快、两端慢」 | 触发模式下按 **acos 正弦模板** 预生成每列时长；`set_trigger(profile=0/1)` 可切回均匀 |

## 2. 评估结论（含用户追加问题：128 列 + 更短列时 + 更高亮度 vs 现状）

### 2.1 硬约束：单列刷新时间不可能再降

- WS2812 每位 1.25µs × 24 bit = **30µs/灯珠**；64 灯珠理论 1.92ms，实测平均 **2.2ms**（`pov refresh us avg≈2.2–2.4ms`）。
- 因此**每列最少 2ms 级**，与固件怎么调参无关（受 LED 协议与单 IO 限制）。

### 2.2 128 列的代价

- 128 列仅"把一帧推完"就需要 `128 × 2.2ms ≈ 282ms`；而儿童挥动的半周期约 **300–450ms**，可用行程 85% ≈ 255–380ms → **没有余量**再给两端慢速列。
- 再叠加正弦时序：中间列要更短，但已被 2ms 刷新下限卡住 → 中段列被迫拉长或被截断，**画面反而压缩/不等宽**，与目的相反。
- 若"128 列只占中间、两边留白"：有效行程更短，但每列时间更少，刷新下限压力更大；两端留白处本来就是低速区，浪费行程。

### 2.3 分辨率其实已经"够用"

以半摆动角 ±50°（总 100°）、棒尖半径 20cm 估算：

| 列数 | 每列角度 | 棒尖弧长 | 与灯珠间距 6.25mm 比 |
|------|---------|---------|---------------------|
| 64 | 1.56° | ≈5.4mm | ≈0.87 个灯间距（接近理想） |
| 128 | 0.78° | ≈2.7mm | ≈0.43 个灯间距（**过采样**） |

64 列时单列弧长已接近一个灯珠间距，继续加密只会让相邻列在空间中重叠 → **更糊**，不是更清晰。

### 2.4 提高亮度的作用

- 亮度只影响**可见度/对比度**，不增加空间分辨率；亮度越高，拖影（动态模糊）与功耗越大。
- 因此「128 列 + 更短列时 + 更高亮度」**理论上不如现状**：分辨率无收益、时序无余量、拖影更重；正确方向是 **64 列 + 正弦时序（本次）+ 适度提高亮度上限（本次）**。

### 2.5 结论

- 保持 **64 列**；用正弦列时序解决"中间列被拉宽"。
- 亮度上限按需从 96 提到 160（锂电推荐）/200（电源余量足够时），仅在需要时语音调。

## 3. 现状分析（已核对代码）

- 亮度：`PovEngine::RenderColumnLocked`（`pov_engine.cc:1261`）用编译期常量 `level_ * DEEP_DOG_POV_BRIGHTNESS_CAP / 8`；`SetBrightnessLevel` 只改 `level_`（0–8）。`StatusJson` 的 `brightness` 同式。
- 触发时序：`PollTriggerLocked` 只在**换向时**算一个固定 `trigger_interval_us_ = clamp(半周期×85%/cols, 2ms, 20ms)`；`TaskLoop` 每列 `scan_next_us_ += trigger_interval_us_`（`pov_engine.cc:418-422`）→ 每列等时，中心角速度大导致**中间列空间被拉宽**、两端被压扁。
- 相机/文档：`DEEP_DOG_POV_BRIGHTNESS_CAP` 注释即"限制全亮电流（Mac USB 供电）"，与"实际接锂电池"场景一致。
- MCP：`set_style(r,g,b,level,color_name)`（`pov_mcp.cc:40-69`）；`set_trigger(enable,axis,min_dps)`。
- 帧缓冲 `stride=64`，`DEEP_DOG_POV_MAX_COLS=64`；改 128 需动核心缓冲，本次不做。

## 4. 需求文档改动（第 1 步）

| 文件 | 动作 | 要点 |
|------|------|------|
| `docs/requirements/pov/POV-08-timing-and-brightness.md` | **新建** | 128 列 vs 64 列的量化评估（第 2 节）、亮度上限策略（默认 96 / 锂电 160 / 上限 255）、正弦列时序公式与参数 |
| `docs/requirements/pov/POV-02-render-modes.md` | 更新 | 画布表增"亮度上限（可调）"行；触发小节增「正弦列时序」说明 |
| `docs/requirements/pov/POV-03-control-mcp.md` | 更新 | `set_style` 增 `cap`；`set_trigger` 增 `profile`；`get_status` 增 `brightness_cap/trigger_profile/scan_iv_*` |
| `docs/requirements/pov/POV-05-product-roadmap.md` | 更新 | 「128 列/更长棒身」标注：**评估否决**，原因指向 POV-08 |
| `docs/requirements/pov/README.md` | 更新 | 文档索引加 POV-08 |
| `docs/requirements/ROADMAP.md` | 更新 | 增 POV-08 行（本轮） |
| `docs/requirements/catalog/FEATURES.md` | 更新 | F1485 亮度上限可调、F1486 正弦列时序 |
| `docs/requirements/catalog/TESTS.md` | 更新 | TC1481、TC1482 |
| `docs/FEATURE_FLAGS.md` | 更新 | 亮度上限与锂电建议、正弦时序默认开 |

## 5. 代码改动

### 5.1 亮度上限可调（`cap`）

- `pov/pov_engine.h`：新增成员 `int brightness_cap_ = DEEP_DOG_POV_BRIGHTNESS_CAP;` 与方法
  `bool SetBrightnessCap(int cap);`（clamp 8..255，返回是否变化）。
- `pov/pov_engine.cc`：
  - `SetBrightnessCap` 实现（加锁改 `brightness_cap_`）。
  - `RenderColumnLocked`：`const int scale = level_ * brightness_cap_ / DEEP_DOG_POV_MAX_BRIGHTNESS_LEVEL;`
  - `StatusJson`：`brightness` 改用 `brightness_cap_`，并新增 `"brightness_cap": brightness_cap_`。
- `pov/pov_mcp.cc` `set_style`：
  - 新增 `Property("cap", kPropertyTypeInteger, -1, -1, 255)`；
  - `cap >= 0` 时 `engine->SetBrightnessCap(cap)`；描述追加"cap 8-255 亮度上限（默认96，接锂电池可调高，断电恢复96）"。
- **不写 NVS**：重启回到 96（用户已确认"默认不变，便于调试"）。

### 5.2 正弦列时序（`profile`）

- `pov/pov_config.h`：
  ```c
  #ifndef DEEP_DOG_POV_TRIGGER_PROFILE_DEFAULT
  #define DEEP_DOG_POV_TRIGGER_PROFILE_DEFAULT 1   /* 1=正弦(acos) 0=均匀 */
  #endif
  #ifndef DEEP_DOG_POV_TRIGGER_MIN_INTERVAL_US
  #define DEEP_DOG_POV_TRIGGER_MIN_INTERVAL_US 1500
  #endif
  #ifndef DEEP_DOG_POV_TRIGGER_MAX_INTERVAL_US
  #define DEEP_DOG_POV_TRIGGER_MAX_INTERVAL_US 30000
  #endif
  ```
- `pov/pov_engine.h`：
  - `int trigger_profile_ = DEEP_DOG_POV_TRIGGER_PROFILE_DEFAULT;`
  - `int64_t scan_iv_us_[DEEP_DOG_POV_MAX_COLS] = {};`、`int scan_iv_count_ = 0;`
  - `void BuildScanProfileLocked();`（用 `cols_`、`half_period_us_`、`interval_ms_`、`trigger_profile_` 生成每列时长）
- `pov/pov_engine.cc`：
  - 匿名命名空间新增 `ComputeScanProfile(int cols, int64_t base_us, int profile, int64_t* out)`：
    - `profile==0`：均匀 `base/cols`（夹到 MIN/MAX）。
    - `profile==1`：`u(k)=acos(1-2k/cols)/π`，`w_k=u(k+1)-u(k)`，权重夹到 `[0.35/cols, 2.5/cols]` 后**重新归一化**，`iv_k=base*w_k` 再夹 `[MIN,MAX]`。
    - `base_us`：`half_period_us_` 有效（60ms–3s）时 `= 半周期 × TRIGGER_SPAN_PERCENT/100`；否则 `= cols × interval_ms × 1000`。
  - `BuildScanProfileLocked()`：调用上函数填 `scan_iv_us_`，`scan_iv_count_ = cols_`。
  - `TaskLoop` 触发分支：`start_new` 时调用 `BuildScanProfileLocked()`；出列后改为
    `const int64_t iv = (scan_col_ < scan_iv_count_ && scan_iv_us_[scan_col_] > 0) ? scan_iv_us_[scan_col_] : trigger_interval_us_;`
    （`scan_next_us_ += iv`，索引用刚画的那一列 `scan_col_`，先取再自增）。
  - `SetTrigger(int enable, int axis, int min_dps, int profile)`：新增 profile（-1 不变 0/1），变更后重建 profile。
  - `SetTiming` 变更列数后重建 profile（若正在等触发则下次 start_new 重建即可，另加立即重建）。
  - `StatusJson`：新增
    `"trigger_profile"`、`"scan_iv_ms_edge"`（第 0 列）、`"scan_iv_ms_mid"`（第 cols/2 列）、`"scan_iv_ms_last"`、`"scan_total_ms"`（用 `ComputeScanProfile` 临时算一份，不依赖是否在挥动，便于自动化断言）。
- `pov/pov_mcp.cc` `set_trigger`：新增 `Property("profile", kPropertyTypeInteger, -1, -1, 1)`，透传。

> 注意：中心列理论时长 `≈0.64×平均`；64 列、半周期 300ms 时中心 ≈2.5ms，刚好高于单面刷新 2.2ms；双面（每条 2.2ms）时中心会被刷新下限"吃满"，属预期（文档写明）。

### 5.3 128 列

- 不改实现；仅在 POV-05 与 POV-08 记录"评估否决 + 数据依据"。

## 6. 测试（`scripts/deep_dog/tests/cases/tc_pov.py`）

- `TC1481-pov-brightness-cap`（F1485）：
  - `set_style(cap=160)` → `true`；`get_status.brightness_cap==160`；
  - `get_status.brightness == level*160/8`（与 level 联动）；
  - 恢复 `set_style(cap=96)` 并断言回到 96。
- `TC1482-pov-scan-profile`（F1486）：
  - `set_trigger(profile=0)` → `get_status.trigger_profile==0`，且 `scan_iv_ms_mid ≈ edge ≈ last`（允许 ±1ms）；
  - `set_trigger(profile=1)` → `trigger_profile==1`，且 `mid < edge && mid < last`；
  - 恢复 `profile=1`。
- 既有 18 条保持不变；总数 18 → **20**。
- TESTS.md / TEST_REPORT 同步。

## 7. 验收

1. 先落盘第 4 节文档。
2. `idf.py build`（本次无新增 .cc，无需 reconfigure）→ 烧录 → monitor 无 panic/WDT。
3. WS-MCP 起后跑 POV 域：**20/20 PASS**。
4. 人工：
   - 语音「亮度上限调到 160」→ `get_status.brightness_cap=160`，整体更亮；重启回 96；
   - 挥动文字：中间列不再明显被拉宽，两端列更"实"，整幅更等宽；
   - `set_trigger(profile=0)` 可对比回旧观感。

## 8. 风险与回滚

| 风险 | 处理 |
|------|------|
| 中心列 2.5ms 仍受 2.2ms 刷新下限约束 | 文档写明；双面时中心由刷新决定 |
| 两端权重被夹到 2.5× 平均，仍可能"边上偏慢" | 可调 `profile` 关回均匀；权重夹紧参数留宏 |
| 提亮到 200+ 时电池/升压供电不足 → 掉压复位 | 文档建议锂电 160、上限 200；默认仍 96 |
| 首帧无半周期，base 用 `cols×interval` | 与现状首帧一致，无回归 |

## 9. 文件清单

**改**：`pov/pov_config.h` · `pov/pov_engine.{h,cc}` · `pov/pov_mcp.cc` · `scripts/deep_dog/tests/cases/tc_pov.py` · 第 4 节全部文档。

**新增**：`docs/requirements/pov/POV-08-timing-and-brightness.md`。
