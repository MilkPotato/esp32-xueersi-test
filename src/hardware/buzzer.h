/**
 * hardware/buzzer.h - 蜂鸣器控制模块
 * GPIO14, PWM (LEDC) 驱动无源蜂鸣器
 */
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void buzzer_init(void);
void buzzer_tone(uint16_t freq, uint16_t duration_ms, uint8_t duty);
void buzzer_click(void);     // 短促按键音
void buzzer_boot(void);      // 开机旋律

#ifdef __cplusplus
}
#endif
