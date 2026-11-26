#pragma once

class PovEngine;
class DeepDogImuSwitch;

/** 创建并启动摇摇棒引擎（POV 剖面）。 */
void DeepDogPovInit(void);

/** 供 MCP / 触摸应用取用；未初始化返回 nullptr。 */
PovEngine* DeepDogPovGetEngine(void);

/** IMU 初始化完成后绑定摆动方向识别（可为 nullptr）。 */
void DeepDogPovSetImuSwitch(DeepDogImuSwitch* sw);
