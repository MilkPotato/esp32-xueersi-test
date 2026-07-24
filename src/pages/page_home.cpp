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

/* ========== LVGL 对象句柄 ========== */
static lv_obj_t *label_wifi    = NULL;   // Wi-Fi 状态 (左上)
static lv_obj_t *label_battery = NULL;   // 电池百分比 (右上)
static lv_obj_t *label_time    = NULL;   // 大号时间
static lv_obj_t *label_date    = NULL;   // 日期
static lv_obj_t *label_sensor  = NULL;   // 光照 + 温度

/* ========== 模拟数据 ========== */
#define CLOCK_START_HOUR  14
#define CLOCK_START_MIN   30

static int   clock_hour   = CLOCK_START_HOUR;
static int   clock_min    = CLOCK_START_MIN;
static int   clock_sec    = 0;
static unsigned long clock_base_ms = 0;

static int   battery_pct  = 85;
static unsigned long last_battery_change = 0;

static void update_clock(void)
{
    unsigned long elapsed = (millis() - clock_base_ms) / 1000;
    int total_sec = CLOCK_START_HOUR * 3600 + CLOCK_START_MIN * 60;
    total_sec = (total_sec + (int)(elapsed % 86400UL)) % 86400;
    clock_hour = total_sec / 3600;
    clock_min  = (total_sec % 3600) / 60;
    clock_sec  = total_sec % 60;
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

    /* Wi-Fi 状态 (左侧) */
    label_wifi = lv_label_create(top_bar, NULL);
    lv_label_set_text(label_wifi, LV_SYMBOL_CLOSE " Not Connected");
    lv_obj_set_style_local_text_color(label_wifi, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_align(label_wifi, top_bar, LV_ALIGN_IN_LEFT_MID, 8, 0);

    /* 电池百分比 (右侧)，使用模拟数据 */
    label_battery = lv_label_create(top_bar, NULL);
    lv_label_set_text(label_battery, "85%");
    lv_obj_set_style_local_text_color(label_battery, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);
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

    /* 日期 (英文格式，避免 CJK 字体缺失) */
    label_date = lv_label_create(center, NULL);
    lv_label_set_text(label_date, "2026-07-22 Wed");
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
    lv_label_set_text(hint, LV_SYMBOL_UP LV_SYMBOL_DOWN " Switch  A OK  B Back");
    lv_obj_set_style_local_text_font(hint, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);
    lv_obj_set_style_local_text_color(hint, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_align(hint, NULL, LV_ALIGN_IN_BOTTOM_MID, 0, -4);

    /* 时钟基准 */
    clock_base_ms = millis();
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

    /* ── 每秒更新时钟 ── */
    update_clock();
    char tmp[48];
    snprintf(tmp, sizeof(tmp), "%02d:%02d:%02d", clock_hour, clock_min, clock_sec);
    lv_label_set_text(label_time, tmp);

    /* 日期（英文格式，避免 CJK 依赖） */
    lv_label_set_text(label_date, "2026-07-22 Wed");

    /* ── 模拟电池（每 10 秒波动一次） ── */
    if (now - last_battery_change > 10000) {
        last_battery_change = now;
        battery_pct += (random(-5, 6));
        if (battery_pct > 90) battery_pct = 90;
        if (battery_pct < 50) battery_pct = 50;

        snprintf(tmp, sizeof(tmp), "%d%%", battery_pct);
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
