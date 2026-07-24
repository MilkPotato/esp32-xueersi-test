/**
 * hardware/sensors.c - 传感器读取实现
 * 光照: ADC1_CH0 (GPIO36), 温度: ADC1_CH3 (GPIO39 NTC)
 */
#include "hardware/sensors.h"
#include <Arduino.h>

#define LIGHT_PIN   36
#define TEMP_PIN    39
#define SMOOTH_SHIFT 2

int   g_light_raw      = 0;
int   g_light_percent  = 0;
int   g_light_display  = 0;
int   g_temp_raw       = 0;
float g_temp_celsius   = 26.0f;

void sensors_init(void)
{
    pinMode(LIGHT_PIN, INPUT);
    pinMode(TEMP_PIN, INPUT);
}

void sensors_read(void)
{
    /* 光照 */
    g_light_raw = analogRead(LIGHT_PIN);
    int pct = constrain(map(g_light_raw, 0, 4095, 0, 100), 0, 100);
    g_light_percent = pct;
    g_light_display = (g_light_display * 3 + pct) >> SMOOTH_SHIFT;

    /* 温度 - NTC 粗略换算 */
    g_temp_raw = analogRead(TEMP_PIN);
    float v = g_temp_raw / 4095.0f * 3.3f;
    float t = 25.0f + (1.5f - v) * 18.0f;
    g_temp_celsius = g_temp_celsius * 0.85f + t * 0.15f;
}
