#ifndef CONFIG_H
#define CONFIG_H

// 自定义板子 - 双唤醒词配置示例
// 此文件展示了如何配置VB6824板子以支持双唤醒词功能

#define CONFIG_LCD_WIDTH 320
#define CONFIG_LCD_HEIGHT 240

// VB6824 UART引脚配置
#define CODEC_TX_GPIO 10
#define CODEC_RX_GPIO 18

// 其他外设引脚
#define I2C_SDA_GPIO 5
#define I2C_SCL_GPIO 6
#define LCD_CS_GPIO 7
#define LCD_DC_GPIO 4

// 双唤醒词功能说明：
//
// 1. 在menuconfig中启用以下配置：
//    - Component config → VB6824 → VB6824 Audio Type → PCM 16K (for dual wake word)
//    - Component config → VB6824 → [*] Enable Dual Wake Word (VB6824 + ESP32)
//
// 2. 在板级代码中使用DualWakeWord类：
//    参考：main/boards/doit-ai-01-kit/doit-ai-01-kit.cc
//
// 3. 支持的唤醒词：
//    - VB6824内置："你好小智"
//    - ESP32自定义：根据ESP-SR模型（如"Hi ESP"）
//
// 4. 硬件要求：
//    - 必须使用VB6824语音芯片
//    - 必须启用PSRAM（ESP32-S3 8MB+）
//    - VB6824配置为PCM输出模式

#endif // CONFIG_H
