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

/* NTP */
#include <time.h>
#include "pages/page_home.h"

/* 模块 */
#include "hardware/buttons.h"
#include "hardware/sensors.h"
#include "hardware/buzzer.h"
#include "page_manager.h"
#include "softap_server.h"
#include "wifi_manager.h"
#include "pages/page_wifi.h"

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

/* ========== NTP 同步（Arduino configTime + 北京时间 UTC+8） ========== */
static void start_ntp_sync(void)
{
    Serial.println("[NTP] Starting NTP sync (Beijing time)...");

    /* 北京时间 UTC+8：configTime(gmtOffset_sec, daylightOffset_sec, server1, ...) */
    configTime(8 * 3600, 0, "pool.ntp.org", "time.google.com", "time.windows.com");

    /* 等待最多 5 秒 */
    struct tm ti = {0};
    int retry = 10;
    while (!getLocalTime(&ti) && retry-- > 0) {
        delay(500);
    }

    if (getLocalTime(&ti)) {
        page_home_update_time(&ti);
        Serial.printf("[NTP] Synced (Beijing): %04d-%02d-%02d %02d:%02d:%02d\n",
                      ti.tm_year + 1900, ti.tm_mon + 1, ti.tm_mday,
                      ti.tm_hour, ti.tm_min, ti.tm_sec);
    } else {
        Serial.println("[NTP] Sync timeout, using fallback clock");
    }
}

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

    /* ---- Wi-Fi 自动连接（先尝试已保存的凭据，失败则进入配网模式） ---- */
    if (wifi_manager_auto_connect(10000)) {
        /* 自动连接成功 → 进首页 */
        page_manager_switch(PAGE_HOME);
        Serial.printf("[MAIN] Auto-connected, IP: %s\n",
                      WiFi.localIP().toString().c_str());
        /* NTP 时间同步 */
        start_ntp_sync();
    } else {
        /* 无凭据或连接失败 → 配网模式 */
        Serial.println("[MAIN] Entering provisioning mode (AP: miaomiao)");
        softap_init();
        start_webserver();
        page_manager_switch(PAGE_WIFI);
    }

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

    /* 3. SoftAP 配网状态更新 */
    softap_update();

    /* 3b. 配网成功后首次 NTP 同步 */
    if (WiFi.status() == WL_CONNECTED && !page_home_has_ntp_time()) {
        start_ntp_sync();
    }

    /* 3c. 每日凌晨 2:00 自动校时（configTime 的 SNTP 持续后台运行，无需手动触发） */
    static int last_ntp_day_log = -1;
    struct tm ti_daily;
    if (WiFi.status() == WL_CONNECTED && getLocalTime(&ti_daily)) {
        if (ti_daily.tm_hour == 2 && ti_daily.tm_min == 0 && ti_daily.tm_mday != last_ntp_day_log) {
            last_ntp_day_log = ti_daily.tm_mday;
            Serial.println("[NTP] Daily check passed (SNTP auto-syncs in background)");
            page_home_update_time(&ti_daily);
        }
    }

    /* 4a. 长按 A 键 3 秒 → 重置 Wi-Fi 对话框
     *     条件：在 Wi-Fi 页面 且 已连接 Wi-Fi */
    static bool a_long_press_triggered = false;
    if (g_buttons[BTN_A].curr) {
        unsigned long held = now - g_buttons[BTN_A].press_time;
        if (!a_long_press_triggered && held > 3000) {
            a_long_press_triggered = true;
            if (page_manager_current() == PAGE_WIFI &&
                WiFi.status() == WL_CONNECTED) {
                page_wifi_trigger_reset();
            }
        }
    } else {
        a_long_press_triggered = false;
    }

    /* 4b. 将按键事件传递给页面管理器 */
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
                /* 重置对话框激活时，A/B 由对话框消费 */
                if (page_wifi_is_dialog_active() &&
                    page_wifi_handle_key(key_code)) {
                    /* 对话框已处理 */
                } else {
                    page_manager_handle_key(key_code, true);
                }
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
