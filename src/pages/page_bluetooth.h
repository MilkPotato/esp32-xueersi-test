/**
 * pages/page_bluetooth.h - 蓝牙引导页面
 */
#pragma once
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

void page_bluetooth_create(lv_obj_t *root);
void page_bluetooth_on_show(void);
void page_bluetooth_on_hide(void);
void page_bluetooth_update(void);

#ifdef __cplusplus
}
#endif
