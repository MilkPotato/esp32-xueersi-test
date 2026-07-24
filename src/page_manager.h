/**
 * page_manager.h - 页面栈管理器
 * 管理多页面的创建、显示、隐藏和切换
 */
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <lvgl.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 页面 ID 枚举 */
typedef enum {
    PAGE_HOME = 0,
    PAGE_WIFI,
    PAGE_BLUETOOTH,
    PAGE_EXTENSION,
    PAGE_COUNT
} page_id_t;

/* 页面结构体 */
typedef struct {
    const char *name;
    void (*on_create)(void);      // 创建 UI 对象
    void (*on_show)(void);        // 页面显示时调用
    void (*on_hide)(void);        // 页面隐藏时调用
    void (*on_destroy)(void);     // 销毁 UI 对象
    void (*on_update)(void);      // 每帧刷新（数据更新）
    lv_obj_t *root;               // 页面根容器
    bool is_active;
} page_t;

/* API */

/**
 * 初始化页面管理器，注册所有页面
 */
void page_manager_init(void);

/**
 * 切换到指定页面
 * @param id 目标页面 ID
 */
void page_manager_switch(page_id_t id);

/**
 * 返回上一页
 */
void page_manager_back(void);

/**
 * 获取当前页面 ID
 */
page_id_t page_manager_current(void);

/**
 * 处理按键事件（供 main loop 调用）
 * @param key_code LVGL 按键码 (LV_KEY_UP/DOWN/ENTER/ESC...)
 * @param pressed  true=按下, false=释放
 */
void page_manager_handle_key(uint16_t key_code, bool pressed);

/**
 * 每帧更新（调用当前页面的 on_update）
 */
void page_manager_update(void);

/* 内部：注册页面的辅助宏 */
#define REGISTER_PAGE(id) extern void page_##id##_create(lv_obj_t *root)
#define PAGE_ROOT(id)     page_##id##_root

#ifdef __cplusplus
}
#endif
