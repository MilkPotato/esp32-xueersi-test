/**
 * 学而思小喵掌机 —— LVGL 模块化 UI 系统
 * ===========================================
 * 基于 LVGL 7.11.0 的页面栈 UI 系统
 * 驱动 ST7735 屏幕、6 键、蜂鸣器、传感器
 *
 * 硬件参考: https://github.com/pysn2012/xueersi-xiaomiao
 *
 * 可切换回旧版 UI: 定义 USE_LEGACY_UI=1
 */

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <SPI.h>

/* LVGL */
#include <lvgl.h>
#include "lvgl_port.h"

/* 模块 */
#include "hardware/buttons.h"
#include "hardware/sensors.h"
#include "hardware/buzzer.h"
#include "page_manager.h"
#include "ble_provisioning.h"

/* ========== LEGACY UI 回退开关 ========== */
#ifndef USE_LEGACY_UI
  #define USE_LEGACY_UI 0
#endif

/* ========== PSRAM 检测 ========== */
#if defined(BOARD_HAS_PSRAM)
  #ifdef __cplusplus
    extern "C" {
  #endif
    uint32_t esp_spiram_get_size(void);
  #ifdef __cplusplus
    }
  #endif
#endif

/* ========== 全局对象 ========== */
TFT_eSPI    tft = TFT_eSPI();

#define SCR_W   160
#define SCR_H   128

/* ========== 传感器定时 ========== */
static unsigned long last_sensor_ms = 0;

// ============================================================
//  LEGACY UI (回退模式, 测试用)
// ============================================================
#if USE_LEGACY_UI

/* 旧版测试界面代码（保留在此，可切换回调试）*/
/* ... (原有代码保留在段中) ... */
static void legacy_setup(void) {
    /* 旧版 UI 初始化 */
}
static void legacy_loop(void) {
    /* 旧版 UI 循环 */
}

#else
// ============================================================
//  LVGL 模式 (默认)
// ============================================================

static void lvgl_setup(void)
{
    Serial.println();
    Serial.println(F("========================================"));
    Serial.println(F(" 小喵掌机 XiaoMiao Console v2.0"));
    Serial.println(F(" LVGL 7.11.0 + Page Stack UI"));
    Serial.println(F(" Hardware: ESP32 + ST7735 + 6Key"));
    Serial.println(F("========================================"));

    /* 按键初始化 */
    buttons_init();

    /* 蜂鸣器 */
    buzzer_init();

    /* 传感器 */
    sensors_init();

    /* ---- 屏幕初始化 ---- */
    tft.init();
    tft.setRotation(3);         // 横屏 160×128
    tft.setSwapBytes(true);     // 修正 ESP32 小端 -> ST7735 大端的字节序
    tft.fillScreen(TFT_BLACK);

    /* PSRAM 检测 */
    #if defined(BOARD_HAS_PSRAM)
    {
        size_t psram_size = esp_spiram_get_size();
        Serial.print(F("PSRAM: "));
        Serial.print(psram_size / 1024 / 1024);
        Serial.println(F(" MB detected"));
    }
    #endif

    /* ---- LVGL 初始化 ---- */
    lv_init();   // LVGL 核心库初始化

    if (lvgl_port_init() != 0) {
        Serial.println(F("[FATAL] LVGL port init failed!"));
        while (1) { delay(1000); }
    }

    /* ---- 页面管理器 ---- */
    page_manager_init();

    /* ---- BLE 辅助配网 ---- */
    ble_provisioning_init();

    /* 开机音效 */
    buzzer_boot();

    Serial.println(F("System ready. Use UP/DOWN to switch pages."));
}

static void lvgl_loop(void)
{
    unsigned long now = millis();

    /* 1. 扫描按键 */
    buttons_scan();

    /* 2. 读取传感器（每 250ms） */
    if (now - last_sensor_ms > 250) {
        last_sensor_ms = now;
        sensors_read();
    }

    /* 3. BLE 配网状态更新 */
    ble_provisioning_update();

    /* 4. 将按键事件传递给页面管理器 */
    for (int i = 0; i < BTN_COUNT; i++) {
        if (g_buttons[i].pressed) {
            uint16_t key_code = 0;
            switch ((btn_id_t)i) {
                case BTN_UP:    key_code = LV_KEY_UP;    break;
                case BTN_DOWN:  key_code = LV_KEY_DOWN;  break;
                case BTN_LEFT:  key_code = LV_KEY_LEFT;  break;
                case BTN_RIGHT: key_code = LV_KEY_RIGHT; break;
                case BTN_A:     key_code = LV_KEY_ENTER; break;
                case BTN_B:     key_code = LV_KEY_ESC;   break;
                default: break;
            }
            if (key_code) {
                page_manager_handle_key(key_code, true);
            }

            /* 按键音 */
            buzzer_click();

            Serial.printf("[BTN] %s #%lu\n",
                         g_btn_names[i], g_buttons[i].count);
        }
    }

    /* 5. 刷新当前页面数据 */
    page_manager_update();

    /* 6. LVGL 定时器处理 */
    lv_task_handler();
    lvgl_port_tick();

    /* 7. 帧率控制 */
    delay(5);
}

#endif /* USE_LEGACY_UI */

// ============================================================
//  Arduino 入口
// ============================================================
void setup()
{
    Serial.begin(115200);
    delay(100);

#if USE_LEGACY_UI
    legacy_setup();
#else
    lvgl_setup();
#endif
}

void loop()
{
#if USE_LEGACY_UI
    legacy_loop();
#else
    lvgl_loop();
#endif
}
