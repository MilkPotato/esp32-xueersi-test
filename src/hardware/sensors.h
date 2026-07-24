/**
 * hardware/sensors.h - 传感器读取模块
 * 光照 (GPIO36 ADC) + 温度 (GPIO39 NTC)
 */
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* 全局传感器值 */
extern int      g_light_raw;
extern int      g_light_percent;
extern int      g_light_display;
extern int      g_temp_raw;
extern float    g_temp_celsius;

/* API */
void sensors_init(void);
void sensors_read(void);

#ifdef __cplusplus
}
#endif
