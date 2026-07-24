/**
 * pages/page_extension.h - 扩展页面（预留）
 */
#pragma once
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

void page_extension_create(lv_obj_t *root);
void page_extension_on_show(void);
void page_extension_on_hide(void);
void page_extension_update(void);

#ifdef __cplusplus
}
#endif
