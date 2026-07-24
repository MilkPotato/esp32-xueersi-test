/**
 * page_wifi.c - Wi-Fi 配网/状态页面
 *
 * 两种模式：
 *   1. 配网模式（未连 Wi-Fi）：显示二维码 + "连接热点 miaomiao 后扫码"
 *   2. 已连模式（已有 Wi-Fi）：显示 SSID + IP + 连接状态
 *
 * 状态:
 *   WAITING:   二维码 + 等待配网
 *   CONNECTING: spinner + 正在连接...
 *   SUCCESS:   配网成功！ + IP
 *   FAILED:    配网失败，请重试
 */
#include "page_wifi.h"
#include "../softap_server.h"
#include "qr_code.h"
#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>
#include <stdio.h>

/* ========== LVGL 句柄 ========== */
static lv_obj_t *label_title      = NULL;
static lv_obj_t *label_state      = NULL;   // 右上角状态
static lv_obj_t *label_ap_hint    = NULL;   // "wifi:miaomiao"

/* 配网模式 - 中央容器 */
static lv_obj_t *center           = NULL;
static lv_obj_t *img_qr           = NULL;
static lv_obj_t *label_hint       = NULL;   // 二维码下方提示

/* 连接态 */
static lv_obj_t *spinner          = NULL;
static lv_obj_t *label_con        = NULL;

/* 成功态（配网流程专用，在 center 内） */
static lv_obj_t *label_ok         = NULL;
static lv_obj_t *label_ip         = NULL;

/* 失败态 */
static lv_obj_t *label_fail       = NULL;

/* 已连接模式（显示在 root 上，不在 center 内） */
static lv_obj_t *label_connected  = NULL;

static prov_state_t last_shown = (prov_state_t)-1;

/* 当前是否因"已连 Wi-Fi"而显示连接信息 */
static bool showing_connected = false;

/* ========== 隐藏所有配网态元素 ========== */
static void hide_prov_states(void)
{
    lv_obj_set_hidden(img_qr,       true);
    lv_obj_set_hidden(label_hint,   true);
    lv_obj_set_hidden(spinner,      true);
    lv_obj_set_hidden(label_con,    true);
    lv_obj_set_hidden(label_ok,     true);
    lv_obj_set_hidden(label_ip,     true);
    lv_obj_set_hidden(label_fail,   true);
}

/* ========== 显示配网状态（center 内） ========== */
static void show_prov_state(prov_state_t st)
{
    if (showing_connected) {
        lv_obj_set_hidden(label_connected, true);
        showing_connected = false;
    }

    hide_prov_states();
    lv_obj_set_hidden(center, false);  /* 确保 center 可见 */
    char buf[64];

    switch (st) {
        case PROV_WAITING:
            lv_obj_set_hidden(img_qr,     false);
            lv_obj_set_hidden(label_hint, false);
            lv_label_set_text(label_state, "Waiting");
            break;

        case PROV_CONNECTING:
            lv_obj_set_hidden(spinner,   false);
            lv_obj_set_hidden(label_con, false);
            snprintf(buf, sizeof(buf), "Connecting %s...", softap_get_ssid());
            lv_label_set_text(label_con, buf);
            lv_label_set_text(label_state, "Connecting...");
            break;

        case PROV_SUCCESS:
            lv_obj_set_hidden(label_ok,  false);
            lv_obj_set_hidden(label_ip,  false);
            lv_label_set_text(label_ok, "Connected!");
            snprintf(buf, sizeof(buf), "IP: %s", softap_get_ip());
            lv_label_set_text(label_ip, buf);
            lv_label_set_text(label_state, "Connected");
            break;

        case PROV_FAILED:
            lv_obj_set_hidden(label_fail, false);
            lv_label_set_text(label_fail, "Connection Failed");
            lv_label_set_text(label_state, "Failed");
            break;
    }

    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, 4);
    last_shown = st;
}

/* ========== 显示"已连接 Wi-Fi"信息（直接绘制在 root 上） ========== */
static void show_connected_info(void)
{
    hide_prov_states();
    lv_obj_set_hidden(center,          true);
    lv_obj_set_hidden(label_connected, false);

    /* 获取 RSSI */
    int rssi = WiFi.RSSI();

    /* 根据信号强度选颜色 */
    uint32_t color;
    if (rssi >= -50)      color = 0x00ff00;  /* 优秀 → 绿 */
    else if (rssi >= -65) color = 0xffdd00;  /* 良好 → 黄 */
    else if (rssi >= -75) color = 0xff8800;  /* 一般 → 橙 */
    else                  color = 0xff0000;  /* 较差 → 红 */

    char buf[96];
    snprintf(buf, sizeof(buf), "Connected: %s\nIP: %s\nRSSI: %d dBm",
             WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(), rssi);
    lv_label_set_text(label_connected, buf);

    lv_obj_set_style_local_text_color(label_connected, LV_LABEL_PART_MAIN,
                                       LV_STATE_DEFAULT, lv_color_hex(color));
    lv_label_set_text(label_state, "已连接");
    lv_obj_align(label_connected, NULL, LV_ALIGN_CENTER, 0, -8);

    showing_connected = true;
    last_shown = (prov_state_t)-2;
}

/* ========== 创建 UI ========== */
void page_wifi_create(lv_obj_t *root)
{
    lv_obj_set_style_local_bg_color(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0x1a1a2e));
    lv_obj_set_style_local_bg_opa(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_COVER);

    /* ── 标题栏 ── */
    lv_obj_t *top = lv_cont_create(root, NULL);
    lv_obj_set_size(top, 160, 20);
    lv_obj_set_pos(top, 0, 0);
    lv_obj_set_style_local_bg_opa(top, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(top, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);

    label_title = lv_label_create(top, NULL);
    lv_label_set_text(label_title, LV_SYMBOL_WIFI " Config");
    lv_obj_set_style_local_text_font(label_title, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_title, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_align(label_title, top, LV_ALIGN_IN_LEFT_MID, 8, 0);

    label_ap_hint = lv_label_create(top, NULL);
    lv_label_set_text(label_ap_hint, "wifi:miaomiao");
    lv_obj_set_style_local_text_font(label_ap_hint, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);
    lv_obj_set_style_local_text_color(label_ap_hint, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xd4af37));
    lv_obj_align(label_ap_hint, top, LV_ALIGN_IN_TOP_MID, 0, 3);

    label_state = lv_label_create(top, NULL);
    lv_label_set_text(label_state, "等待配网");
    lv_obj_set_style_local_text_font(label_state, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);
    lv_obj_set_style_local_text_color(label_state, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_align(label_state, top, LV_ALIGN_IN_RIGHT_MID, -8, 0);

    /* ── "已连接"标签（直接挂在 root 上，初始隐藏） ── */
    label_connected = lv_label_create(root, NULL);
    lv_label_set_text(label_connected, "");
    lv_obj_set_style_local_text_font(label_connected, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_connected, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0x00ff00));
    lv_obj_set_hidden(label_connected, true);

    /* ── 中央容器（配网模式用） ── */
    center = lv_cont_create(root, NULL);
    lv_cont_set_layout(center, LV_LAYOUT_COLUMN_MID);
    lv_cont_set_fit(center, LV_FIT_TIGHT);
    lv_obj_set_style_local_bg_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);
    lv_obj_set_style_local_border_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);

    /* 二维码 */
    img_qr = lv_img_create(center, NULL);
    lv_img_set_src(img_qr, &qr_img);

    /* 提示（两行，避免 160px 宽度截断） */
    label_hint = lv_label_create(center, NULL);
    lv_label_set_text(label_hint, "Connect to 'miaomiao'\nthen scan QR");
    lv_obj_set_width(label_hint, 145);
    lv_obj_set_style_local_text_color(label_hint, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));
    lv_obj_set_style_local_text_font(label_hint, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_12);

    /* 连接中 */
    spinner = lv_spinner_create(center, NULL);
    lv_obj_set_size(spinner, 28, 28);

    label_con = lv_label_create(center, NULL);
    lv_label_set_text(label_con, "Connecting...");
    lv_obj_set_style_local_text_color(label_con, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_set_style_local_text_font(label_con, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);

    /* 成功 */
    label_ok = lv_label_create(center, NULL);
    lv_label_set_text(label_ok, "配网成功！");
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

    /* 失败 */
    label_fail = lv_label_create(center, NULL);
    lv_label_set_text(label_fail, "配网失败，请重试");
    lv_obj_set_style_local_text_color(label_fail, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xff4444));
    lv_obj_set_style_local_text_font(label_fail, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);

    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, 4);
    show_prov_state(PROV_WAITING);
}

/* ========== 生命周期 ========== */
void page_wifi_on_show(void)
{
    last_shown = (prov_state_t)-1;
    page_wifi_update();
}

void page_wifi_on_hide(void) {}

void page_wifi_update(void)
{
    static bool was_connected = false;
    bool now_connected = (WiFi.status() == WL_CONNECTED);

    /* 检测 Wi-Fi 状态变化 */
    if (now_connected != was_connected) {
        was_connected = now_connected;

        if (now_connected && softap_get_state() == PROV_WAITING) {
            /* 重连成功 → 显示连接信息（修复黑屏问题） */
            show_connected_info();
            Serial.printf("[WIFI] Reconnected, showing info\n");
            return;
        }
        if (!now_connected) {
            /* 断开 → 恢复待机 */
            page_wifi_reset_to_idle();
            return;
        }
    }

    /* 已连 Wi-Fi 且不在配网流程中 → 显示连接信息 */
    if (now_connected && softap_get_state() == PROV_WAITING) {
        if (!showing_connected) {
            show_connected_info();
            Serial.printf("[WIFI] Showing connected info\n");
        }
        return;
    }

    /* 配网流程：跟随 softap_get_state() */
    prov_state_t st = softap_get_state();
    if (st != last_shown) {
        show_prov_state(st);
        Serial.printf("[WIFI] State: %d\n", (int)st);
    }
}

/* ========== 重置网络对话框 ========== */
static lv_obj_t *reset_dialog    = NULL;
static lv_obj_t *dialog_btn_a    = NULL;
static lv_obj_t *dialog_btn_b    = NULL;

static void dialog_confirm_cb(lv_obj_t *obj, lv_event_t event)
{
    if (event != LV_EVENT_CLICKED) return;
    (void)obj;

    lv_obj_del(reset_dialog);
    reset_dialog = NULL;
    dialog_btn_a = NULL;
    dialog_btn_b = NULL;

    Serial.println("[WIFI] Clearing WiFi credentials and restarting...");
    Preferences pref;
    pref.begin("wifi", false);
    pref.clear();
    pref.end();

    delay(500);
    ESP.restart();
}

static void dialog_cancel_cb(lv_obj_t *obj, lv_event_t event)
{
    if (event != LV_EVENT_CLICKED) return;
    (void)obj;

    lv_obj_del(reset_dialog);
    reset_dialog = NULL;
    dialog_btn_a = NULL;
    dialog_btn_b = NULL;

    Serial.println("[WIFI] Reset cancelled");
}

void page_wifi_trigger_reset(void)
{
    if (reset_dialog) return;  /* 防重入 */

    Serial.println("[WIFI] Triggering reset dialog...");

    /* ─── 1. 创建弹框容器 ─── */
    reset_dialog = lv_cont_create(lv_disp_get_scr_act(NULL), NULL);
    lv_obj_set_size(reset_dialog, 140, 90);
    lv_obj_align(reset_dialog, NULL, LV_ALIGN_CENTER, 0, 0);

    /* 深灰色背景，区别于黑色屏幕 */
    lv_obj_set_style_local_bg_color(reset_dialog, LV_OBJ_PART_MAIN,
                                     LV_STATE_DEFAULT, lv_color_hex(0x333333));
    lv_obj_set_style_local_bg_opa(reset_dialog, LV_OBJ_PART_MAIN,
                                   LV_STATE_DEFAULT, LV_OPA_COVER);
    /* 金色边框，醒目 */
    lv_obj_set_style_local_border_width(reset_dialog, LV_OBJ_PART_MAIN,
                                         LV_STATE_DEFAULT, 2);
    lv_obj_set_style_local_border_color(reset_dialog, LV_OBJ_PART_MAIN,
                                         LV_STATE_DEFAULT, lv_color_hex(0xd4af37));
    /* 圆角 */
    lv_obj_set_style_local_radius(reset_dialog, LV_OBJ_PART_MAIN,
                                   LV_STATE_DEFAULT, 8);

    /* ─── 2. 提示文字 ─── */
    lv_obj_t *label = lv_label_create(reset_dialog, NULL);
    lv_label_set_text(label, "Reset Wi-Fi?");
    lv_obj_set_style_local_text_font(label, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label, LV_LABEL_PART_MAIN,
                                       LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_align(label, NULL, LV_ALIGN_IN_TOP_MID, 0, 14);

    /* ─── 3. A OK 按钮 ─── */
    dialog_btn_a = lv_btn_create(reset_dialog, NULL);
    lv_obj_set_size(dialog_btn_a, 60, 30);
    lv_obj_align(dialog_btn_a, NULL, LV_ALIGN_CENTER, -50, 20);
    lv_obj_set_event_cb(dialog_btn_a, dialog_confirm_cb);
    lv_obj_t *la = lv_label_create(dialog_btn_a, NULL);
    lv_label_set_text(la, "A OK");
    lv_obj_set_style_local_text_color(la, LV_LABEL_PART_MAIN,
                                       LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_align(la, NULL, LV_ALIGN_CENTER, 0, 0);

    /* ─── 4. B Cancel 按钮 ─── */
    dialog_btn_b = lv_btn_create(reset_dialog, NULL);
    lv_obj_set_size(dialog_btn_b, 70, 30);
    lv_obj_align(dialog_btn_b, NULL, LV_ALIGN_CENTER, 50, 20);
    lv_obj_set_event_cb(dialog_btn_b, dialog_cancel_cb);
    lv_obj_t *lb = lv_label_create(dialog_btn_b, NULL);
    lv_label_set_text(lb, "B Cancel");
    lv_obj_set_style_local_text_color(lb, LV_LABEL_PART_MAIN,
                                       LV_STATE_DEFAULT, LV_COLOR_WHITE);
    lv_obj_align(lb, NULL, LV_ALIGN_CENTER, 0, 0);
}

bool page_wifi_is_dialog_active(void)
{
    return (reset_dialog != NULL);
}

bool page_wifi_handle_key(uint16_t key_code)
{
    if (!reset_dialog) return false;

    if (key_code == LV_KEY_ENTER) {
        /* 模拟点击确认按钮 */
        lv_event_send(dialog_btn_a, LV_EVENT_CLICKED, NULL);
        return true;
    }
    if (key_code == LV_KEY_ESC) {
        /* 模拟点击取消按钮 */
        lv_event_send(dialog_btn_b, LV_EVENT_CLICKED, NULL);
        return true;
    }
    return false;  /* 其他键传递给 page_manager */
}

void page_wifi_reset_to_idle(void)
{
    if (showing_connected) {
        lv_obj_set_hidden(label_connected, true);
        showing_connected = false;
    }
    show_prov_state(PROV_WAITING);
    Serial.println("[WIFI] Reset to idle (QR code shown)");
}

void page_wifi_set_connected_info(const char *ssid, const char *ip, int rssi)
{
    /* 由外部事件调用（如 Wi-Fi 事件回调），强制刷新连接信息 */
    if (!label_connected) return;

    show_connected_info();  /* 内部会读取 WiFi.RSSI() 和 WiFi.SSID() */

    /* 如果传入了自定义 SSID/IP，覆盖自动获取的值 */
    if (ssid && ip) {
        uint32_t color;
        if (rssi >= -50)      color = 0x00ff00;
        else if (rssi >= -65) color = 0xffdd00;
        else if (rssi >= -75) color = 0xff8800;
        else                  color = 0xff0000;

        char buf[96];
        snprintf(buf, sizeof(buf), "Connected: %s\nIP: %s\nRSSI: %d dBm",
                 ssid, ip, rssi);
        lv_label_set_text(label_connected, buf);
        lv_obj_set_style_local_text_color(label_connected, LV_LABEL_PART_MAIN,
                                           LV_STATE_DEFAULT, lv_color_hex(color));
    }
}
