/**
 * page_wifi.c - Wi-Fi 配网页面（集成 BLE 辅助配网）
 *
 * 通过 BLE Provisioning 模块接收手机端 Wi-Fi 凭证。
 * 四种状态动态切换:
 *   1. IDLE:      二维码占位 + "Scan QR code to pair"
 *   2. CONNECTING: spinner + "Connecting to [SSID]..."
 *   3. CONNECTED:  "Connected to [SSID]" + IP
 *   4. FAILED:     "Connection failed, please retry"
 */
#include "page_wifi.h"
#include "../ble_provisioning.h"
#include "qr_code.h"
#include <Arduino.h>
#include <stdio.h>

/* ========== LVGL 对象句柄 ========== */
/* 标题栏 */
static lv_obj_t *label_title  = NULL;
static lv_obj_t *label_state  = NULL;   // 右侧状态文字

/* 中央容器 */
static lv_obj_t *center       = NULL;

/* 未连接态 (IDLE) */
static lv_obj_t *img_qr       = NULL;   // 二维码图像
static lv_obj_t *label_hint   = NULL;   // "Scan QR code to pair"

/* 连接态 (CONNECTING) */
static lv_obj_t *spinner      = NULL;
static lv_obj_t *label_con    = NULL;   // "Connecting to ..."

/* 已连接态 (CONNECTED) */
static lv_obj_t *label_ok     = NULL;
static lv_obj_t *label_ip     = NULL;

/* 失败态 (FAILED) */
static lv_obj_t *label_fail   = NULL;

/* ========== 上次显示的状态，避免重复刷新 ========== */
static prov_state_t last_shown_state = (prov_state_t)-1;

/* ========== 工具: 隐藏所有状态元素 ========== */
static void hide_all_states(void)
{
    lv_obj_set_hidden(img_qr,     true);
    lv_obj_set_hidden(label_hint, true);
    lv_obj_set_hidden(spinner,    true);
    lv_obj_set_hidden(label_con,  true);
    lv_obj_set_hidden(label_ok,   true);
    lv_obj_set_hidden(label_ip,   true);
    lv_obj_set_hidden(label_fail, true);
}

/* ========== 显示当前状态 ========== */
static void show_prov_state(prov_state_t state)
{
    hide_all_states();
    char buf[64];

    switch (state) {
        case PROV_IDLE:
            lv_obj_set_hidden(img_qr,      false);
            lv_obj_set_hidden(label_hint,  false);
            lv_label_set_text(label_state, "Scan QR Code");
            break;

        case PROV_CONNECTING: {
            lv_obj_set_hidden(spinner,   false);
            lv_obj_set_hidden(label_con, false);
            snprintf(buf, sizeof(buf), "Connecting to %s...",
                     ble_provisioning_get_ssid());
            lv_label_set_text(label_con, buf);
            lv_label_set_text(label_state, "Connecting...");
            break;
        }

        case PROV_SUCCESS: {
            lv_obj_set_hidden(label_ok,  false);
            lv_obj_set_hidden(label_ip,  false);
            snprintf(buf, sizeof(buf), "Connected to %s",
                     ble_provisioning_get_ssid());
            lv_label_set_text(label_ok, buf);
            snprintf(buf, sizeof(buf), "IP: %s", ble_provisioning_get_ip());
            lv_label_set_text(label_ip, buf);
            lv_label_set_text(label_state, "Connected");
            break;
        }

        case PROV_FAILED_WRONG_PASSWORD:
            lv_obj_set_hidden(label_fail, false);
            lv_label_set_text(label_fail, "Wrong Password, Retry");
            lv_label_set_text(label_state, "Wrong Password");
            break;

        case PROV_FAILED_NETWORK_NOT_FOUND:
            lv_obj_set_hidden(label_fail, false);
            lv_label_set_text(label_fail, "Network Not Found");
            lv_label_set_text(label_state, "Not Found");
            break;

        case PROV_FAILED_TIMEOUT:
            lv_obj_set_hidden(label_fail, false);
            lv_label_set_text(label_fail, "Connection Timed Out");
            lv_label_set_text(label_state, "Timeout");
            break;

        default:
            break;
    }

    /* 重新居中（状态切换后子元素增减，容器尺寸变化） */
    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, 4);
    last_shown_state = state;
}

/* ========== 创建 UI ========== */
void page_wifi_create(lv_obj_t *root)
{
    /* 页面背景 */
    lv_obj_set_style_local_bg_color(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0x1a1a2e));
    lv_obj_set_style_local_bg_opa(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_COVER);

    /* ── 标题栏 ── */
    lv_obj_t *top = lv_cont_create(root, NULL);
    lv_obj_set_size(top, 160, 20);
    lv_obj_set_pos(top, 0, 0);
    lv_obj_set_style_local_bg_opa(top, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(top, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);

    /* 左侧标题 */
    label_title = lv_label_create(top, NULL);
    lv_label_set_text(label_title, LV_SYMBOL_WIFI " Provisioning");
    lv_obj_set_style_local_text_font(label_title, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_title, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_align(label_title, top, LV_ALIGN_IN_LEFT_MID, 8, 0);

    /* 右侧状态 */
    label_state = lv_label_create(top, NULL);
    lv_label_set_text(label_state, "Scan QR Code");
    lv_obj_set_style_local_text_font(label_state, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);
    lv_obj_set_style_local_text_color(label_state, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_align(label_state, top, LV_ALIGN_IN_RIGHT_MID, -8, 0);

    /* ── 中央容器 ── 先创建子控件，最后统一 align */
    center = lv_cont_create(root, NULL);
    lv_cont_set_layout(center, LV_LAYOUT_COLUMN_MID);
    lv_cont_set_fit(center, LV_FIT_TIGHT);
    lv_obj_set_style_local_bg_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);
    lv_obj_set_style_local_border_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);

    /* ─── IDLE: 二维码 (预生成 80x80 RGB565 位图) ───
     * URL: https://milkpotato.github.io/esp32-xueersi-test/provisioning.html
     * 位图生成工具: Python qrcode 库 (见 scripts/gen_qrcode.py) */
    img_qr = lv_img_create(center, NULL);
    lv_img_set_src(img_qr, &qr_img);

    /* 提示 "Scan QR code to pair" */
    label_hint = lv_label_create(center, NULL);
    lv_label_set_text(label_hint, "Scan QR code to pair");
    lv_obj_set_style_local_text_color(label_hint, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_set_style_local_text_font(label_hint, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);

    /* ─── CONNECTING: spinner + 文字 ─── */
    spinner = lv_spinner_create(center, NULL);
    lv_obj_set_size(spinner, 28, 28);

    label_con = lv_label_create(center, NULL);
    lv_label_set_text(label_con, "Connecting...");
    lv_obj_set_style_local_text_color(label_con, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_set_style_local_text_font(label_con, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);

    /* ─── CONNECTED: 已连接信息 ─── */
    label_ok = lv_label_create(center, NULL);
    lv_label_set_text(label_ok, "Connected");
    lv_obj_set_style_local_text_color(label_ok, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0x00ff00));
    lv_obj_set_style_local_text_font(label_ok, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);

    label_ip = lv_label_create(center, NULL);
    lv_label_set_text(label_ip, "IP: 0.0.0.0");
    lv_obj_set_style_local_text_color(label_ip, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_set_style_local_text_font(label_ip, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);

    /* ─── FAILED: 错误提示 ─── */
    label_fail = lv_label_create(center, NULL);
    lv_label_set_text(label_fail, "Connection Failed");
    lv_obj_set_style_local_text_color(label_fail, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xff4444));
    lv_obj_set_style_local_text_font(label_fail, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);

    /* 所有子控件创建完毕 → 居中 */
    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, 4);

    /* 初始显示 IDLE */
    show_prov_state(PROV_IDLE);
}

/* ========== 页面生命周期 ========== */
void page_wifi_on_show(void)
{
    last_shown_state = (prov_state_t)-1;  // 强制刷新
    page_wifi_update();
}

void page_wifi_on_hide(void) {}

void page_wifi_update(void)
{
    /* 从 BLE 配网模块读取当前状态 */
    prov_state_t prov = ble_provisioning_get_state();

    /* 仅在状态变化时刷新 LVGL UI，减少开销 */
    if (prov != last_shown_state) {
        show_prov_state(prov);

        Serial.printf("[WIFI] State change: %d -> %d\n",
                      (int)last_shown_state, (int)prov);
    }
}
