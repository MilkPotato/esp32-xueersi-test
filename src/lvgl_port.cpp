/**
 * lvgl_port.c - LVGL 显示/输入适配层
 *
 * 显示：通过 TFT_eSPI::pushImage() 推送 LVGL 缓冲区数据到 ST7735
 * 输入：读取 g_buttons[] 全局按键状态，映射为 LVGL 按键事件
 *
 * 缓冲区策略：
 *   优先从 PSRAM 分配两个全屏缓冲区 (2×40KB=80KB)
 *   失败则降级到内部 SRAM
 */
#include "lvgl_port.h"
#include "hardware/buttons.h"
#include <Arduino.h>
#include <TFT_eSPI.h>

/* ========== 外部引用 ========== */
extern TFT_eSPI      tft;

/* ========== 显示缓冲区 ========== */
#define DISP_BUF_SIZE  (160 * 128)   /* 一个全屏的像素数 */

static lv_color_t *buf1 = NULL;
static lv_color_t *buf2 = NULL;
static lv_disp_buf_t disp_buf;
static lv_disp_drv_t disp_drv;

/* ========== 显示刷新回调 ========== */
static void lvgl_flush_cb(lv_disp_drv_t *drv, const lv_area_t *area, lv_color_t *color_p)
{
    int32_t x1 = area->x1;
    int32_t y1 = area->y1;
    int32_t x2 = area->x2;
    int32_t y2 = area->y2;
    int32_t w  = x2 - x1 + 1;
    int32_t h  = y2 - y1 + 1;

    /* 将 LVGL 缓冲区数据直接推送到 TFT 显示屏 */
    /* pushImage() 需要 uint16_t*，lv_color_t 在 16位色深下也是 uint16_t */
    tft.pushImage(x1, y1, w, h, (uint16_t *)color_p);

    /* 通知 LVGL 刷新完成 */
    lv_disp_flush_ready(drv);
}

/* ========== 输入设备回调 ==========
 * 读取 g_buttons[]，边缘触发上报 LVGL 按键码
 */
static bool lvgl_read_cb(lv_indev_drv_t *drv, lv_indev_data_t *data)
{
    static bool last_state[BTN_COUNT] = {false};

    data->key = 0;
    data->state = LV_INDEV_STATE_REL;

    for (int i = 0; i < BTN_COUNT; i++) {
        bool curr = g_buttons[i].curr;

        /* 边缘触发：仅当从 0->1 时上报 */
        if (curr && !last_state[i]) {
            data->state = LV_INDEV_STATE_PR;

            switch ((btn_id_t)i) {
                case BTN_UP:    data->key = LV_KEY_UP;    break;
                case BTN_DOWN:  data->key = LV_KEY_DOWN;  break;
                case BTN_LEFT:  data->key = LV_KEY_LEFT;  break;
                case BTN_RIGHT: data->key = LV_KEY_RIGHT; break;
                case BTN_A:     data->key = LV_KEY_ENTER; break;
                case BTN_B:     data->key = LV_KEY_ESC;   break;
                default: break;
            }
        }
        last_state[i] = curr;
    }

    return false;  /* No more data to process */
}

/* ========== 缓冲区分配 ========== */
static lv_color_t *alloc_disp_buffer(size_t size)
{
    lv_color_t *buf = NULL;

    /* 优先 PSRAM */
#if defined(BOARD_HAS_PSRAM)
    buf = (lv_color_t *)heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (buf) {
        Serial.printf("[LVGL] Display buffer allocated from PSRAM (%zu bytes)\n", size);
        return buf;
    }
    Serial.println("[LVGL] PSRAM allocation failed, trying internal RAM...");
#endif

    /* 降级到内部 SRAM */
    buf = (lv_color_t *)heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (buf) {
        Serial.printf("[LVGL] Display buffer allocated from SRAM (%zu bytes)\n", size);
        return buf;
    }

    Serial.printf("[LVGL] FATAL: Failed to allocate display buffer (%zu bytes)!\n", size);
    return NULL;
}

/* ========== 初始化 ========== */
int lvgl_port_init(void)
{
    Serial.println("[LVGL] Initializing...");

    /* 1. 分配显示缓冲区 */
    size_t buf_size = DISP_BUF_SIZE * sizeof(lv_color_t);
    buf1 = alloc_disp_buffer(buf_size);
    if (!buf1) return -1;

    buf2 = alloc_disp_buffer(buf_size);
    if (!buf2) {
        /* 单缓冲区也能工作，只是效率低些 */
        Serial.println("[LVGL] Second buffer not available, using single buffer");
    }

    /* 2. 初始化 LVGL 显示缓冲区 */
    lv_disp_buf_init(&disp_buf, buf1, buf2, DISP_BUF_SIZE);

    /* 3. 注册显示驱动 */
    lv_disp_drv_init(&disp_drv);
    disp_drv.hor_res  = 160;
    disp_drv.ver_res  = 128;
    disp_drv.flush_cb = lvgl_flush_cb;
    disp_drv.buffer   = &disp_buf;
    lv_disp_drv_register(&disp_drv);

    /* 4. 注册输入设备 */
    static lv_indev_drv_t indev_drv;
    lv_indev_drv_init(&indev_drv);
    indev_drv.type  = LV_INDEV_TYPE_KEYPAD;
    indev_drv.read_cb = lvgl_read_cb;
    lv_indev_drv_register(&indev_drv);

    Serial.println("[LVGL] Initialization complete");
    return 0;
}

void lvgl_port_tick(void)
{
    lv_tick_inc(5);
}
