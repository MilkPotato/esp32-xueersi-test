/**
 * lvgl_port.h - LVGL 显示驱动 + 输入设备适配接口
 */
#pragma once

#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * 初始化 LVGL 显示驱动与输入设备
 * 需在 tft.init() 和 tft.setRotation() 之后调用
 * @return 0=成功, -1=缓冲区分配失败
 */
int lvgl_port_init(void);

/**
 * LVGL 心跳更新
 * 在 loop() 中周期调用
 */
void lvgl_port_tick(void);

#ifdef __cplusplus
}
#endif
