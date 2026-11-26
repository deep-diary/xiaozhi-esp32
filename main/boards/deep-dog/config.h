#ifndef _BOARD_CONFIG_H_
#define _BOARD_CONFIG_H_

#include <driver/gpio.h>

/**
 * 板级硬件 IO（引脚 / 总线脚位）。
 * 产品功能开关见 board_features.h；模块参数见各 *_config.h。
 * 联调剖面说明见 FEATURE_FLAGS.md。
 */

/* -------- 自由引出脚 GPIO38/48：运行时模式（CFG-02） --------
 * 编译期：38/48 相关软件栈**全部编入**（*_AVAILABLE 恒为 1）；
 * 运行期：由 ext_pin/ 决定生效模式（NVS + 配置中心下发，重启生效）。
 *
 * 必须用 #define 数值（不能仅用 enum）：#if 里未定义的标识符一律当 0，
 * 若用 enum 常量比较会出现 NONE==CAN 恒真，MODE_STR 误报 can。
 */
#define DEEP_DOG_EXT_PIN_NONE  0
#define DEEP_DOG_EXT_PIN_CAN   1
#define DEEP_DOG_EXT_PIN_UART  2
#define DEEP_DOG_EXT_PIN_RS485 3
#define DEEP_DOG_EXT_PIN_PWM   4
#define DEEP_DOG_EXT_PIN_IO    5
#define DEEP_DOG_EXT_PIN_AD    6
#define DEEP_DOG_EXT_PIN_LED   7

typedef int deep_dog_ext_pin_mode_t;

/** 编译期兜底模式：无 NVS / 无下发时的最后一道兜底（运行期生效模式由 ext_pin/ 决定，
 *  见 docs/requirements/config/CFG-02-ext-pin-runtime-mode.md）。
 *  默认 CAN 单电机：A=38 TX / B=48 RX，见 docs/requirements/motor/01-can-hw-profile.md。
 *
 *  注意：下面这个 `#ifndef` 只是「本文件的原值」。board_features.h（本文件末尾 include）
 *  会按 `DEEP_DOG_PROFILE` 剖面 `#undef` 后重定义它（CFG-03 §3.2），故：
 *    - CAN 产品链剖面（CAN_COMM / MOTOR / DOG）下，兜底模式由剖面给成 CAN，改这里无效；
 *    - 只有 `DEEP_DOG_PROFILE_FULL` 才沿用下面的值 ——
 *      云台 / 灯带 / 串口等自定义模式请选 FULL（或直接 `-DDEEP_DOG_EXT_PIN_MODE=…`）。 */
#ifndef DEEP_DOG_EXT_PIN_MODE
#define DEEP_DOG_EXT_PIN_MODE DEEP_DOG_EXT_PIN_CAN
#endif

#define DEEP_DOG_EXT_PIN_A_GPIO GPIO_NUM_38
#define DEEP_DOG_EXT_PIN_B_GPIO GPIO_NUM_48

/* 运行时统一切换：所有引出脚外设栈均编入，故 *_AVAILABLE 恒为 1（CFG-02 §4.1） */
#define DEEP_DOG_CAN_AVAILABLE   1
#define DEEP_DOG_UART_AVAILABLE  1
#define DEEP_DOG_RS485_AVAILABLE 1
#define DEEP_DOG_PWM_AVAILABLE   1
#define DEEP_DOG_IO_AVAILABLE    1
#define DEEP_DOG_AD_AVAILABLE    1
#define DEEP_DOG_LED_AVAILABLE   1

/** 编译期默认模式字符串：仅日志 / 兜底用；上报走运行时（ext_pin/） */
#if DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_CAN
#define DEEP_DOG_EXT_PIN_MODE_STR "can"
#elif DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_UART
#define DEEP_DOG_EXT_PIN_MODE_STR "uart"
#elif DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_RS485
#define DEEP_DOG_EXT_PIN_MODE_STR "rs485"
#elif DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_PWM
#define DEEP_DOG_EXT_PIN_MODE_STR "pwm"
#elif DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_IO
#define DEEP_DOG_EXT_PIN_MODE_STR "io"
#elif DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_AD
#define DEEP_DOG_EXT_PIN_MODE_STR "ad"
#elif DEEP_DOG_EXT_PIN_MODE == DEEP_DOG_EXT_PIN_LED
#define DEEP_DOG_EXT_PIN_MODE_STR "led"
#else
#define DEEP_DOG_EXT_PIN_MODE_STR "none"
#endif

#include "board_features.h"

#define AUDIO_INPUT_SAMPLE_RATE  16000
#define AUDIO_OUTPUT_SAMPLE_RATE 16000

#define AUDIO_I2S_GPIO_MCLK GPIO_NUM_45
#define AUDIO_I2S_GPIO_WS GPIO_NUM_41
#define AUDIO_I2S_GPIO_BCLK GPIO_NUM_39
#define AUDIO_I2S_GPIO_DIN  GPIO_NUM_40
#define AUDIO_I2S_GPIO_DOUT GPIO_NUM_42

#define AUDIO_CODEC_PA_PIN       GPIO_NUM_46
#define AUDIO_CODEC_I2C_SDA_PIN  GPIO_NUM_4
#define AUDIO_CODEC_I2C_SCL_PIN  GPIO_NUM_5
#ifndef I2C_MASTER_FREQ_HZ
#define I2C_MASTER_FREQ_HZ       (400 * 1000)
#endif
#define AUDIO_CODEC_ES8311_ADDR  ES8311_CODEC_DEFAULT_ADDR

#define BUILTIN_LED_GPIO        GPIO_NUM_NC
#define BOOT_BUTTON_GPIO        GPIO_NUM_0
#define VOLUME_UP_BUTTON_GPIO   GPIO_NUM_NC
#define VOLUME_DOWN_BUTTON_GPIO GPIO_NUM_NC

#define DISPLAY_WIDTH   240
#define DISPLAY_HEIGHT  240
#define DISPLAY_MIRROR_X false
#define DISPLAY_MIRROR_Y false
#define DISPLAY_SWAP_XY false

#define DISPLAY_OFFSET_X  0
#define DISPLAY_OFFSET_Y  0

#define DISPLAY_DC_GPIO     GPIO_NUM_43
#define DISPLAY_CS_GPIO     GPIO_NUM_44
#define DISPLAY_CLK_GPIO    GPIO_NUM_21
#define DISPLAY_MOSI_GPIO   GPIO_NUM_47
#define DISPLAY_RST_GPIO    GPIO_NUM_NC

#define DISPLAY_BACKLIGHT_PIN GPIO_NUM_46
#define DISPLAY_BACKLIGHT_OUTPUT_INVERT false

/* Camera：与 ESP-SparkBot 一致；SCCB 与 ES8311 共用 I2C0 */
#define SPARKBOT_CAMERA_XCLK      (GPIO_NUM_15)
#define SPARKBOT_CAMERA_PCLK      (GPIO_NUM_13)
#define SPARKBOT_CAMERA_VSYNC     (GPIO_NUM_6)
#define SPARKBOT_CAMERA_HSYNC     (GPIO_NUM_7)
#define SPARKBOT_CAMERA_D0        (GPIO_NUM_11)
#define SPARKBOT_CAMERA_D1        (GPIO_NUM_9)
#define SPARKBOT_CAMERA_D2        (GPIO_NUM_8)
#define SPARKBOT_CAMERA_D3        (GPIO_NUM_10)
#define SPARKBOT_CAMERA_D4        (GPIO_NUM_12)
#define SPARKBOT_CAMERA_D5        (GPIO_NUM_18)
#define SPARKBOT_CAMERA_D6        (GPIO_NUM_17)
#define SPARKBOT_CAMERA_D7        (GPIO_NUM_16)

#define SPARKBOT_CAMERA_PWDN      (GPIO_NUM_NC)
#define SPARKBOT_CAMERA_RESET     (GPIO_NUM_NC)
/* OV3660：驱动各 DVP 格式均要求 20MHz 输入时钟（OV2640 为 16MHz） */
#define SPARKBOT_CAMERA_XCLK_FREQ (20000000)
#ifndef DEEP_DOG_CAMERA_INIT_DELAY_MS
#define DEEP_DOG_CAMERA_INIT_DELAY_MS 200
#endif
#ifndef DEEP_DOG_CAMERA_INIT_RETRIES
#define DEEP_DOG_CAMERA_INIT_RETRIES 2
#endif
#ifndef DEEP_DOG_CAMERA_INIT_RETRY_GAP_MS
#define DEEP_DOG_CAMERA_INIT_RETRY_GAP_MS 300
#endif
/** 摄像头方向（EspVideo SetHMirror / SetVFlip）；SparkBot 默认均为 0；上下反了可试 V_FLIP=1 或 H+V 均为 1 */
#ifndef DEEP_DOG_CAMERA_H_MIRROR
#define DEEP_DOG_CAMERA_H_MIRROR 0
#endif
#ifndef DEEP_DOG_CAMERA_V_FLIP
#define DEEP_DOG_CAMERA_V_FLIP 1
#endif
#define SPARKBOT_LEDC_TIMER       (LEDC_TIMER_0)
#define SPARKBOT_LEDC_CHANNEL     (LEDC_CHANNEL_0)

#define SPARKBOT_CAMERA_SIOD      (GPIO_NUM_NC)
#define SPARKBOT_CAMERA_SIOC      (GPIO_NUM_NC)

/* 触摸按键 */
#define TOUCH_BUTTON1_GPIO       (GPIO_NUM_1)
#define TOUCH_BUTTON2_GPIO       (GPIO_NUM_2)
#define TOUCH_BUTTON3_GPIO       (GPIO_NUM_3)

/* 灯带：运行时 LED 模式时 DIN=gpio_a(38)、count=24（仅在生效模式为 led 时初始化）
 * 可覆盖 DEEP_DOG_LED_STRIP_GPIO；灯带不是 IO 的一种用法，走 LED_ENABLE */
#ifndef DEEP_DOG_LED_STRIP_GPIO
#define DEEP_DOG_LED_STRIP_GPIO  DEEP_DOG_EXT_PIN_A_GPIO
#endif
#ifndef DEEP_DOG_LED_STRIP_COUNT
#define DEEP_DOG_LED_STRIP_COUNT 24
#endif

/* 摇摇棒（POV）：独立于 EXT_PIN 模式，POV 剖面下独占 48/38。
 * 参数（列数/间隔/亮度等）见 pov/pov_config.h。 */
#ifndef DEEP_DOG_POV_STRIP0_GPIO
#define DEEP_DOG_POV_STRIP0_GPIO GPIO_NUM_48
#endif
#ifndef DEEP_DOG_POV_STRIP0_COUNT
#define DEEP_DOG_POV_STRIP0_COUNT 64
#endif
#ifndef DEEP_DOG_POV_STRIP1_GPIO
#define DEEP_DOG_POV_STRIP1_GPIO GPIO_NUM_38
#endif
#ifndef DEEP_DOG_POV_STRIP1_COUNT
#define DEEP_DOG_POV_STRIP1_COUNT 64
#endif
#ifndef DEEP_DOG_POV_STRIP1_ENABLE
#define DEEP_DOG_POV_STRIP1_ENABLE 0
#endif
/* 背面按列反向扫描（同画面、从背面看方向正确）；0=与正面完全同序 */
#ifndef DEEP_DOG_POV_STRIP1_MIRROR_COLS
#define DEEP_DOG_POV_STRIP1_MIRROR_COLS 1
#endif

#endif // _BOARD_CONFIG_H_
