/**
 * pages/page_home.h - 首页（仪表盘）
 */
#pragma once
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

void page_home_create(lv_obj_t *root);
void page_home_on_show(void);
void page_home_on_hide(void);
void page_home_update(void);

#ifdef __cplusplus
}
#endif
