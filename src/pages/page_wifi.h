/**
 * pages/page_wifi.h - Wi-Fi 配网页面
 */
#pragma once
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

void page_wifi_create(lv_obj_t *root);
void page_wifi_on_show(void);
void page_wifi_on_hide(void);
void page_wifi_update(void);

#ifdef __cplusplus
}
#endif
