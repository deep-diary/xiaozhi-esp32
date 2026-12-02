## LL-015 自相关测音高：静音被锁成 941Hz、真音高偏高 7%

- **现象**：POV `sound` 模式切到 `source=1`（音高）后，静音时串口/状态里 `sound_pitch_hz` 间歇为 941 或 1000Hz、灯条亮到 60–64 颗；
  播放 196/392/784Hz 正弦时分别识别为 210/421/842Hz（系统性偏高约 7%）。
- **根因**：
  1. 普通归一化自相关 `acc/energy` 对白噪声是 `≈(N-lag)/N`，lag 越小值越大 → 必然锁到**最短 lag**（16kHz/17≈941Hz），
     静音也“有音高”；改用 **NSDF**（`2Σx[i]x[i+τ]/Σ(x[i]²+x[i+τ]²)`，白噪声≈0）可根治。
  2. 换 NSDF 后静音仍报 941Hz：941 恰是 `min_lag`。低频底噪（电源/空调哼声，几十 Hz）
     在 lag 区间内是一条**单调下降的旁瓣**，没有内部极大；旧兜底逻辑「取第一个 ≥90% 峰值」把它当成了峰。
     → 只接受区间**内部局部极大**，无内部极大直接判无效。
  3. 偏高 7% 也是「第一个 ≥90% 峰值」造成（落在真峰之前）；取 90% 峰值的**局部极大**再做**抛物线插值**即可。
- **正确做法**：
  ```text
  1) 频率范围 150–900Hz（lag 17–106），1024 点、去直流、energy>1e6 门限；
  2) NSDF 归一化，取全局峰值 best；best < 0.55 判无效；
  3) 找第一个 norms[k] >= 0.9*best 且为内部局部极大的 k；找不到 → 无效；
  4) 抛物线插值 lag 后 f = 16000/lag_refined；
  5) 连续 3 帧相对变化 ≤6% 才认，250ms 无稳定音高清零。
  ```
  验证方法（不用串口，避免 monitor 复位把 ES8311 弄静音）：
  ```bash
  # 生成正弦 wav 后 afplay 播放，同时用 WS-MCP 轮询 self.pov.get_status
  /Users/blue/.espressif/python_env/idf5.5_py3.9_env/bin/python /tmp/pov_pitch_verify.py
  ```
- **相关文件**：`main/boards/deep-dog/pov/pov_engine.cc`（`UpdateSoundLocked`）、`pov/pov_config.h`、`docs/requirements/pov/POV-07-sound-and-ambient.md`
