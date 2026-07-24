/**
 * hardware/buttons.c - 按键扫描实现
 * 去抖 15ms，支持边缘检测
 */
#include "hardware/buttons.h"
#include <Arduino.h>

/* 引脚定义 */
#define PIN_UP     2
#define PIN_DOWN   13
#define PIN_LEFT   27
#define PIN_RIGHT  35
#define PIN_A      34
#define PIN_B      12

const uint8_t g_btn_pins[BTN_COUNT] = {
    PIN_UP, PIN_DOWN, PIN_LEFT, PIN_RIGHT, PIN_A, PIN_B
};

const char *g_btn_names[BTN_COUNT] = {
    "UP", "DOWN", "LEFT", "RIGHT", "A", "B"
};

btn_state_t g_buttons[BTN_COUNT] = {0};

void buttons_init(void)
{
    for (int i = 0; i < BTN_COUNT; i++) {
        pinMode(g_btn_pins[i], INPUT_PULLUP);
        g_buttons[i].curr = false;
        g_buttons[i].prev = false;
        g_buttons[i].pressed = false;
        g_buttons[i].released = false;
        g_buttons[i].last_change = 0;
        g_buttons[i].count = 0;
    }
}

void buttons_scan(void)
{
    unsigned long now = millis();
    for (int i = 0; i < BTN_COUNT; i++) {
        bool val = (digitalRead(g_btn_pins[i]) == LOW);  // LOW = pressed
        g_buttons[i].pressed = false;
        g_buttons[i].released = false;

        if (val != g_buttons[i].curr) {
            if (now - g_buttons[i].last_change > 15) {  // 15ms debounce
                g_buttons[i].prev   = g_buttons[i].curr;
                g_buttons[i].curr   = val;
                g_buttons[i].last_change = now;
                g_buttons[i].pressed  = ( val && !g_buttons[i].prev);
                g_buttons[i].released = (!val &&  g_buttons[i].prev);
                if (g_buttons[i].pressed) {
                    g_buttons[i].count++;
                    g_buttons[i].press_time = now;
                }
            }
        }
    }
}
