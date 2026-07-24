/**
 * page_home.c - 首页仪表盘
 *
 * 布局 (160x128):
 *   y 0-15:   顶部状态栏 (Wi-Fi 左侧 / 电池右侧)
 *   y 16-111: 中央区域 (时间 + 日期 + 传感器, 整体居中)
 *   y 112-127:底部按键提示栏 (居中)
 *
 * 颜色主题: 背景 #1a1a2e, 时间金色 #d4af37, 普通文字白色, 提示灰色 #aaaaaa
 */
#include "page_home.h"
#include "../hardware/sensors.h"

#include <Arduino.h>
#include <stdio.h>

/* 电池 ADC 引脚（根据硬件修改，-1 = 禁用 ADC 采集，显示 --%） */
#define BATTERY_ADC_PIN  -1

/* ========== LVGL 对象句柄 ========== */
static lv_obj_t *label_wifi    = NULL;   // Wi-Fi 状态 (左上)
static lv_obj_t *label_battery = NULL;   // 电池百分比 (右上)
static lv_obj_t *label_time    = NULL;   // 大号时间
static lv_obj_t *label_date    = NULL;   // 日期
static lv_obj_t *label_sensor  = NULL;   // 光照 + 温度

/* ========== 时间管理 ========== */
/* 无 NTP 时的后备时间 */
#define FALLBACK_START_HOUR  14
#define FALLBACK_START_MIN   30
static int   f_hour   = FALLBACK_START_HOUR;
static int   f_min    = FALLBACK_START_MIN;
static int   f_sec    = 0;
static unsigned long f_base_ms = 0;

/* NTP 同步标志 */
static bool  ntp_time_valid = false;

static int   battery_pct  = -1;   /* -1 = 未采集到 */
static unsigned long last_battery_change = 0;

/* 读取电池电量百分比（返回 -1 表示无法采集） */
static int read_battery(void)
{
#if BATTERY_ADC_PIN >= 0
    int raw = analogRead(BATTERY_ADC_PIN);
    if (raw == 0) return -1;
    float voltage = raw * (3.3f / 4095.0f);
    /* 假定 2:1 分压（经电阻分压后 ADC 读到实际电压的一半） */
    float battery_v = voltage * 2.0f;
    /* 锂电池 3.0V–4.2V → 0%–100% */
    int pct = (int)((battery_v - 3.0f) / (4.2f - 3.0f) * 100.0f);
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    return pct;
#else
    return -1;
#endif
}

/* ========== 创建 UI ========== */
void page_home_create(lv_obj_t *root)
{
    /* 页面背景 */
    lv_obj_set_style_local_bg_color(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0x1a1a2e));
    lv_obj_set_style_local_bg_opa(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_COVER);

    /* ── 顶部状态栏容器 ── */
    lv_obj_t *top_bar = lv_cont_create(root, NULL);
    lv_obj_set_size(top_bar, 160, 16);
    lv_obj_set_pos(top_bar, 0, 0);
    lv_obj_set_style_local_bg_opa(top_bar, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(top_bar, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);

    /* Wi-Fi 图标（仅图标，无文字；灰色=未连接，后期可动态改绿） */
    label_wifi = lv_label_create(top_bar, NULL);
    lv_label_set_text(label_wifi, LV_SYMBOL_WIFI);
    lv_obj_set_style_local_text_color(label_wifi, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0x888888));
    lv_obj_align(label_wifi, top_bar, LV_ALIGN_IN_LEFT_MID, 8, 0);

    /* 电池百分比 */
    label_battery = lv_label_create(top_bar, NULL);
    battery_pct = read_battery();
    lv_label_set_text(label_battery, battery_pct >= 0 ? "---%" : "--%");
    lv_obj_set_style_local_text_color(label_battery, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_align(label_battery, top_bar, LV_ALIGN_IN_RIGHT_MID, -8, 0);

    /* ── 中央信息区 ──
     *  注意: 先创建所有子控件，最后再 align 居中，
     *  否则容器尺寸为 0 时 align 会定位错误。          */
    lv_obj_t *center = lv_cont_create(root, NULL);
    lv_cont_set_layout(center, LV_LAYOUT_COLUMN_MID);
    lv_cont_set_fit(center, LV_FIT_TIGHT);
    lv_obj_set_style_local_bg_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    /* 移除默认边框 */
    lv_obj_set_style_local_border_width(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);
    lv_obj_set_style_local_border_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);

    /* 时间 (金色大号) */
    label_time = lv_label_create(center, NULL);
    lv_label_set_text(label_time, "14:30:25");
    lv_obj_set_style_local_text_font(label_time, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_20);
    lv_obj_set_style_local_text_color(label_time, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xd4af37));

    /* 日期 (NTP 同步后更新) */
    label_date = lv_label_create(center, NULL);
    lv_label_set_text(label_date, "----/--/--");
    lv_obj_set_style_local_text_font(label_date, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_date, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);

    /* 传感器行 (带图标) */
    label_sensor = lv_label_create(center, NULL);
    lv_label_set_text(label_sensor, LV_SYMBOL_CHARGE " Light: 85%  |  Temp: 26.5C");
    lv_obj_set_style_local_text_font(label_sensor, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_sensor, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);

    /* 子控件创建完毕 → 再居中（此时容器已有实际尺寸） */
    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, -10);

    /* ── 底部按键提示（居中） ── */
    lv_obj_t *hint = lv_label_create(root, NULL);
    lv_label_set_text(hint, "A OK    B Back");
    lv_obj_set_style_local_text_font(hint, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);
    lv_obj_set_style_local_text_color(hint, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_align(hint, NULL, LV_ALIGN_IN_BOTTOM_MID, 0, -4);

    /* 后备时钟基准 */
    f_base_ms = millis();
}

/* ========== NTP 时间更新（由外部调用） ========== */
void page_home_update_time(struct tm *timeinfo)
{
    if (!timeinfo) return;
    ntp_time_valid = true;
    /* 立即用 NTP 时间刷新显示，page_home_update 持续跟进 */
    page_home_update();
}

bool page_home_has_ntp_time(void)
{
    return ntp_time_valid;
}

/* ========== 页面生命周期 ========== */
void page_home_on_show(void)
{
    page_home_update();
}

void page_home_on_hide(void) {}

void page_home_update(void)
{
    unsigned long now = millis();
    char tmp[48];

    if (ntp_time_valid) {
        /* ── 系统时间驱动（NTP 同步后，一秒一秒正常走） ── */
        struct tm ti;
        if (getLocalTime(&ti)) {
            strftime(tmp, sizeof(tmp), "%H:%M:%S", &ti);
            lv_label_set_text(label_time, tmp);
            strftime(tmp, sizeof(tmp), "%Y-%m-%d %a", &ti);
            lv_label_set_text(label_date, tmp);
        }
    } else {
        /* ── 后备模拟时钟（无 NTP 时） ── */
        unsigned long elapsed = (now - f_base_ms) / 1000;
        int total = (FALLBACK_START_HOUR * 3600 + FALLBACK_START_MIN * 60
                    + (int)(elapsed % 86400UL)) % 86400;
        snprintf(tmp, sizeof(tmp), "%02d:%02d:%02d",
                 total / 3600, (total % 3600) / 60, total % 60);
        lv_label_set_text(label_time, tmp);
        lv_label_set_text(label_date, "----/--/--");
    }

    /* ── 电池电量（每 10 秒采集一次） ── */
    if (now - last_battery_change > 10000) {
        last_battery_change = now;
        battery_pct = read_battery();

        if (battery_pct >= 0) {
            snprintf(tmp, sizeof(tmp), "%d%%", battery_pct);
        } else {
            snprintf(tmp, sizeof(tmp), "--%%");
        }
        lv_label_set_text(label_battery, tmp);
    }

    /* ── 每 2 秒更新传感器 ── */
    static unsigned long last_sensor_ms = 0;
    if (now - last_sensor_ms > 2000) {
        last_sensor_ms = now;
        snprintf(tmp, sizeof(tmp), LV_SYMBOL_CHARGE " Light: %d%%  |  Temp: %.1fC",
                 g_light_display, g_temp_celsius);
        lv_label_set_text(label_sensor, tmp);
    }
}
