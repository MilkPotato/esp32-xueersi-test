/**
 * page_extension.c - 扩展页面（预留）
 *
 * 布局:
 *   中央显示 "LV_SYMBOL_SETTINGS Extensions" + "Coming Soon..."
 *   整体居中
 */
#include "page_extension.h"
#include <Arduino.h>

/* ========== LVGL 对象句柄 ========== */
static lv_obj_t *label_title = NULL;
static lv_obj_t *label_dev   = NULL;

/* ========== 创建 UI ========== */
void page_extension_create(lv_obj_t *root)
{
    /* 页面背景 */
    lv_obj_set_style_local_bg_color(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, lv_color_hex(0x1a1a2e));
    lv_obj_set_style_local_bg_opa(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_COVER);

    /* ── 中央区域 ── 先创建子控件，最后 align */
    lv_obj_t *center = lv_cont_create(root, NULL);
    lv_cont_set_layout(center, LV_LAYOUT_COLUMN_MID);
    lv_cont_set_fit(center, LV_FIT_TIGHT);
    lv_obj_set_style_local_bg_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_style_local_border_width(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, 0);
    lv_obj_set_style_local_border_opa(center, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);

    /* 扩展功能图标 + 标题 */
    label_title = lv_label_create(center, NULL);
    lv_label_set_text(label_title, LV_SYMBOL_SETTINGS " Extensions");
    lv_obj_set_style_local_text_font(label_title, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_title, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, LV_COLOR_WHITE);

    /* "Coming Soon..." */
    label_dev = lv_label_create(center, NULL);
    lv_label_set_text(label_dev, "Coming Soon...");
    lv_obj_set_style_local_text_font(label_dev, LV_LABEL_PART_MAIN,
                                     LV_STATE_DEFAULT, &lv_font_montserrat_14);
    lv_obj_set_style_local_text_color(label_dev, LV_LABEL_PART_MAIN,
                                      LV_STATE_DEFAULT, lv_color_hex(0xaaaaaa));

    /* 所有子控件创建完毕 → 居中 */
    lv_obj_align(center, NULL, LV_ALIGN_CENTER, 0, -10);
}

/* ========== 页面生命周期 ========== */
void page_extension_on_show(void) {}
void page_extension_on_hide(void) {}

void page_extension_update(void)
{
    static unsigned long last = 0;
    unsigned long now = millis();

    if (now - last > 5000) {
        last = now;
        Serial.println("[EXT] Extension page active");
    }
}
