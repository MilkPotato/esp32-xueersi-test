/**
 * pages/page_home.h - 首页（仪表盘）
 */
#pragma once
#include <lvgl.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

void page_home_create(lv_obj_t *root);
void page_home_on_show(void);
void page_home_on_hide(void);
void page_home_update(void);

/**
 * 从 NTP 同步时间后更新首页时钟
 * @param timeinfo 已同步的 tm 结构体
 */
void page_home_update_time(struct tm *timeinfo);

/**
 * 获取当前是否已有 NTP 同步时间
 */
bool page_home_has_ntp_time(void);

#ifdef __cplusplus
}
#endif
