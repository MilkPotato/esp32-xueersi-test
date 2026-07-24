/**
 * hardware/buttons.h - 按键扫描模块
 * 从 main.cpp 抽取，管理 6 个按键的状态检测
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 按键枚举 */
typedef enum {
    BTN_UP = 0,
    BTN_DOWN,
    BTN_LEFT,
    BTN_RIGHT,
    BTN_A,
    BTN_B,
    BTN_COUNT
} btn_id_t;

/* 按键状态结构 */
typedef struct {
    bool curr;           // 当前电平 (true=按下)
    bool prev;           // 上次电平
    bool pressed;        // 上升沿（刚按下）
    bool released;       // 下降沿（刚释放）
    unsigned long last_change;
    unsigned long press_time;
    uint32_t count;      // 按下次数
} btn_state_t;

/* 全局按键状态（供 LVGL 端口读取） */
extern btn_state_t g_buttons[BTN_COUNT];
extern const uint8_t g_btn_pins[BTN_COUNT];
extern const char *g_btn_names[BTN_COUNT];

/* API */
void buttons_init(void);
void buttons_scan(void);

#ifdef __cplusplus
}
#endif
