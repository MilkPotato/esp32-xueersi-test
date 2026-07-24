/**
 * hardware/buzzer.c - 蜂鸣器控制实现
 * 使用 LEDC (PWM) 驱动无源蜂鸣器 GPIO14
 */
#include "hardware/buzzer.h"
#include <Arduino.h>

#define BUZZER_PIN 14

void buzzer_init(void)
{
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);
}

void buzzer_tone(uint16_t freq, uint16_t duration_ms, uint8_t duty)
{
    ledcSetup(0, freq, 8);
    ledcAttachPin(BUZZER_PIN, 0);
    ledcWrite(0, duty);
    delay(duration_ms);
    ledcWrite(0, 0);
    ledcDetachPin(BUZZER_PIN);
}

void buzzer_click(void)
{
    buzzer_tone(1200, 30, 100);
}

void buzzer_boot(void)
{
    buzzer_tone(659, 80, 100);
    delay(90);
    buzzer_tone(784, 80, 100);
    delay(90);
    buzzer_tone(1047, 120, 100);
}
