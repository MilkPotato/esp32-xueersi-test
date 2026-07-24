/**
 * page_manager.c - 页面栈管理器实现
 *
 * 页面生命周期：create → show（激活）→ hide（停用）→ destroy
 * 按键 UP/DOWN 切换页面，A/ENTER 确认，B/ESC 返回
 */
#include "page_manager.h"

/* 引入各页面的创建函数 */
#include "pages/page_home.h"
#include "pages/page_wifi.h"
#include "pages/page_bluetooth.h"
#include "pages/page_extension.h"

#include <Arduino.h>

/* ========== 页面注册表 ========== */
static page_t pages[PAGE_COUNT];
static page_id_t current_page = PAGE_HOME;
static page_id_t prev_page    = PAGE_HOME;
static bool initialized = false;

/* ========== 内部辅助 ========== */
static void hide_all_pages(void)
{
    for (int i = 0; i < PAGE_COUNT; i++) {
        if (pages[i].root) {
            lv_obj_set_hidden(pages[i].root, true);
        }
        pages[i].is_active = false;
    }
}

static void show_page(page_id_t id)
{
    if (id < 0 || id >= PAGE_COUNT) return;
    if (!pages[id].root) return;

    lv_obj_set_hidden(pages[id].root, false);
    pages[id].is_active = true;

    if (pages[id].on_show) {
        pages[id].on_show();
    }

    /* 刷新显示 */
    lv_task_handler();
}

static void hide_page(page_id_t id)
{
    if (id < 0 || id >= PAGE_COUNT) return;
    if (!pages[id].root) return;

    if (pages[id].on_hide) {
        pages[id].on_hide();
    }

    lv_obj_set_hidden(pages[id].root, true);
    pages[id].is_active = false;
}

/* ========== 页面创建包装 ========== */
static void create_page(page_id_t id, lv_obj_t *parent)
{
    if (id < 0 || id >= PAGE_COUNT) return;

    lv_obj_t *root = lv_cont_create(parent, NULL);
    lv_obj_set_size(root, 160, 128);
    lv_obj_set_pos(root, 0, 0);
    lv_obj_set_style_local_bg_opa(root, LV_OBJ_PART_MAIN, LV_STATE_DEFAULT, LV_OPA_TRANSP);
    lv_obj_set_hidden(root, true);  // 初始隐藏

    pages[id].root = root;

    switch (id) {
        case PAGE_HOME:      page_home_create(root);      break;
        case PAGE_WIFI:      page_wifi_create(root);      break;
        case PAGE_BLUETOOTH: page_bluetooth_create(root);  break;
        case PAGE_EXTENSION: page_extension_create(root);  break;
        default: break;
    }
}

/* ========== API 实现 ========== */

void page_manager_init(void)
{
    Serial.println("[PAGE] Initializing page manager...");

    /* 注册所有页面 */
    pages[PAGE_HOME] = (page_t){
        .name = "Home",
        .on_create  = NULL,   // 在 create_page 中直接调用
        .on_show    = page_home_on_show,
        .on_hide    = page_home_on_hide,
        .on_destroy = NULL,
        .on_update  = page_home_update,
        .root       = NULL,
        .is_active  = false
    };

    pages[PAGE_WIFI] = (page_t){
        .name = "WiFi",
        .on_show    = page_wifi_on_show,
        .on_hide    = page_wifi_on_hide,
        .on_update  = page_wifi_update,
        .root       = NULL,
        .is_active  = false
    };

    pages[PAGE_BLUETOOTH] = (page_t){
        .name = "Bluetooth",
        .on_show    = page_bluetooth_on_show,
        .on_hide    = page_bluetooth_on_hide,
        .on_update  = page_bluetooth_update,
        .root       = NULL,
        .is_active  = false
    };

    pages[PAGE_EXTENSION] = (page_t){
        .name = "Extension",
        .on_show    = page_extension_on_show,
        .on_hide    = page_extension_on_hide,
        .on_update  = page_extension_update,
        .root       = NULL,
        .is_active  = false
    };

    /* 创建所有页面的根容器 */
    lv_obj_t *scr = lv_disp_get_scr_act(NULL);
    for (int i = 0; i < PAGE_COUNT; i++) {
        create_page((page_id_t)i, scr);
    }

    /* 显示首页 */
    hide_all_pages();
    show_page(PAGE_HOME);
    current_page = PAGE_HOME;
    prev_page    = PAGE_HOME;

    initialized = true;
    Serial.println("[PAGE] Page manager ready");
}

void page_manager_switch(page_id_t id)
{
    if (!initialized) return;
    if (id == current_page) return;
    if (id < 0 || id >= PAGE_COUNT) return;
    if (!pages[id].root) return;

    Serial.printf("[PAGE] Switch: %s -> %s\n",
                  pages[current_page].name, pages[id].name);

    prev_page = current_page;
    hide_page(current_page);
    show_page(id);
    current_page = id;

    lv_task_handler();
}

void page_manager_back(void)
{
    if (current_page != PAGE_HOME) {
        page_manager_switch(PAGE_HOME);
    }
}

page_id_t page_manager_current(void)
{
    return current_page;
}

void page_manager_handle_key(uint16_t key_code, bool pressed)
{
    if (!pressed) return;  // 仅按下时触发

    switch (key_code) {
        case LV_KEY_UP: {
            /* 循环切换到上一页 */
            page_id_t prev = (page_id_t)((current_page - 1 + PAGE_COUNT) % PAGE_COUNT);
            page_manager_switch(prev);
            break;
        }
        case LV_KEY_DOWN: {
            /* 循环切换到下一页 */
            page_id_t next = (page_id_t)((current_page + 1) % PAGE_COUNT);
            page_manager_switch(next);
            break;
        }
        case LV_KEY_ENTER:
            /* A 键：交给当前页处理，或确认 */
            break;
        case LV_KEY_ESC:
            /* B 键：返回上一页/首页 */
            page_manager_back();
            break;
        default:
            break;
    }
}

void page_manager_update(void)
{
    if (!initialized) return;

    /* 更新当前页 */
    if (pages[current_page].on_update) {
        pages[current_page].on_update();
    }
}
