/**
 * page_bluetooth.c - 蓝牙引导页面
 *
 * 布局:
 *   标题栏 "LV_SYMBOL_BLUETOOTH Bluetooth" (左上)
 *   中央区域: MAC 地址 + 连接状态 + 重置按钮 (整体居中)
 */
#include "page_bluetooth.h"
#include <Arduino.h>
#include <stdio.h>

/* ========== 状态 ========== */
typedef enum {
    BT_WAITING,
    BT_CONNECTED,
    BT_FAILED
} bt_state_t;

static bt_state_t bt_state = BT_WAITING;
static char mac_str[24] = "00:00:00:00:00:00";

/* ========== LVGL 对象句柄 ========== */
static lv_obj_t *label_title  = NULL;
static lv_obj_t *label_mac    = NULL;
static lv_obj_t *label_status = NULL;
static lv_obj_t *btn_reset    = NULL;
static lv_obj_t *label_btn    = NULL;

/* ========== 读取 MAC 地址 ========== */
static void read_mac(void)
{
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_BT);
    snprintf(mac_str, sizeof(mac_str), "MAC: %02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

/* ========== 按钮事件 ========== */
static void btn_reset_cb(lv_obj_t *obj, lv_event_t event)
{
    if (event == LV_EVENT_CLICKED) {
        (void)obj;
        Serial.println("[BT] Reset BLE advertising...");
        lv_label_set_text(label_status, "Resetting...");
        bt_state = BT_WAITING;
        lv_label_set_text(label_status, "Waiting for Connection...");
    }
}

/* ========== 创建 UI ========== */
void page_bluetooth_create(lv_obj_t *root)
{
    /* 页面背景 */
    lv_obj_set_style_local_bg_color(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0x1a1a2e));
    lv_obj_set_style_local_bg_opa(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_COVER);

    /* 读取 MAC */
    read_mac();

    /* ── 标题栏 ── */
    lv_obj_t *top = lv_cont_create(root, NULL);
    lv_obj_set_size(top, 160, 20);
    lv_obj_set_pos(top, 0, 0);
    lv_obj_set_style_local_bg_opa(top, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(top, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);

    label_title = lv_label_create(top, NULL);
    lv_label_set_text(label_title, LV_SYMBOL_BLUETOOTH " Bluetooth");
    lv_obj_set_style_local_text_font(label_title, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_title, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_align(label_title, top, LV_ALIGN_IN_LEFT_MID, 8, 0);

    /* ── 中央区域 ── 先创建子控件，最后 align */
    lv_obj_t *center = lv_cont_create(root, NULL);
    lv_cont_set_layout(center, LV_LAYOUT_COLUMN_MID);
    lv_cont_set_fit(center, LV_FIT_TIGHT);
    lv_obj_set_style_local_bg_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);
    lv_obj_set_style_local_border_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);

    /* MAC 地址 */
    label_mac = lv_label_create(center, NULL);
    lv_label_set_text(label_mac, mac_str);
    lv_obj_set_style_local_text_font(label_mac, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_mac, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);

    /* 连接状态 */
    label_status = lv_label_create(center, NULL);
    lv_label_set_text(label_status, "Waiting for Connection...");
    lv_obj_set_style_local_text_font(label_status, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_status, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));

    /* 重置按钮 */
    btn_reset = lv_btn_create(center, NULL);
    lv_obj_set_size(btn_reset, 100, 30);
    lv_obj_set_event_cb(btn_reset, btn_reset_cb);

    label_btn = lv_label_create(btn_reset, NULL);
    lv_label_set_text(label_btn, "Reset Bluetooth");
    lv_obj_align(label_btn, NULL, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_local_text_color(label_btn, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);

    /* 所有子控件创建完毕 → 居中（上移 10px 避免遮挡底部） */
    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, -10);
}

/* ========== 页面生命周期 ========== */
void page_bluetooth_on_show(void)
{
    lv_label_set_text(label_status, "Waiting for Connection...");
    bt_state = BT_WAITING;
}

void page_bluetooth_on_hide(void) {}

void page_bluetooth_update(void)
{
    static unsigned long last = 0;
    unsigned long now = millis();

    if (now - last > 3000) {
        last = now;
        Serial.println("[BT] Page active (BLE not yet implemented)");
    }
}
