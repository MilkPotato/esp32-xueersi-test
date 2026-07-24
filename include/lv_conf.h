/**
 * lv_conf.h - LVGL 7.11.0 Configuration for 学而思掌机
 * 按精简原则启用必要组件，控制固件体积
 */


#define LV_CONF_H 1
#define LV_LVGL_H_INCLUDE_SIMPLE 1

/* 颜色深度：ST7735 是 16-bit RGB565 */
#define LV_COLOR_DEPTH 16
#define LV_COLOR_16_SWAP 0

/* 坐标类型 */
#define LV_COORD_SIZE 16
typedef int16_t lv_coord_t;

/* 显示分辨率 */
#define LV_HOR_RES_MAX 160
#define LV_VER_RES_MAX 128

/* 内存池大小 (从 PSRAM 分配，给 LVGL 使用) */
#define LV_MEM_CUSTOM 1
#define LV_MEM_SIZE (80UL * 1024UL)

/* 显示缓冲区大小 (两个全屏 160*128*2 = 40KB) */
#define LV_DPI 100

/* ─── 基础功能 ─── */
#define LV_USE_OBJ_REALIGN 0
#define LV_USE_SHADOW 0
#define LV_USE_GROUP 1

/* ─── 控件 (按需启用) ─── */
#define LV_USE_BTN 1
#define LV_USE_LABEL 1
#define LV_USE_IMG 1
#define LV_USE_LINE 1
#define LV_USE_PAGE 1
#define LV_USE_CONT 1
#define LV_USE_BAR 1
#define LV_USE_SLIDER 0
#define LV_USE_SWITCH 0
#define LV_USE_CHART 0
#define LV_USE_TABLE 0
#define LV_USE_CHECKBOX 0
#define LV_USE_DROPDOWN 0
#define LV_USE_ROLLER 0
#define LV_USE_TEXTAREA 0
#define LV_USE_CANVAS 0
#define LV_USE_ARC 1
#define LV_USE_SPINNER 1
#define LV_USE_LIST 1
#define LV_USE_SPINBOX 0
#define LV_USE_TILEVIEW 0
#define LV_USE_WIN 0
#define LV_USE_TABVIEW 0
#define LV_USE_METER 0
#define LV_USE_IMGBTN 0
#define LV_USE_CPICKER 0
#define LV_USE_LED 0
#define LV_USE_MSGBOX 0
#define LV_USE_TEXT 0
#define LV_USE_BTNMATRIX 0
#define LV_USE_KEYBOARD 0
#define LV_USE_CALENDAR 0
#define LV_USE_QRCODE 0
#define LV_USE_OBJMASK 0
#define LV_USE_ANIMIMG 0
#define LV_USE_GAUGE 0

/* ─── 字体 ─── */
#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_28 0
#define LV_FONT_DEFAULT &lv_font_montserrat_14

/* ─── 主题 (使用极简 empty 主题) ─── */
#define LV_USE_THEME_DEFAULT 1
#define LV_USE_THEME_EMPTY 1
#define LV_USE_THEME_MATERIAL 0
#define LV_USE_THEME_MONO 0
#define LV_USE_THEME_TEMPLATE 0
#define LV_THEME_DEFAULT_INIT lv_theme_empty_init
#define LV_THEME_DEFAULT_COLOR_PRIMARY lv_color_hex(0x1a1a2e)
#define LV_THEME_DEFAULT_COLOR_SECONDARY lv_color_hex(0xd4af37)
#define LV_THEME_DEFAULT_FLAG 0

/* ─── 日志 ─── */
#define LV_USE_LOG 0
#define LV_LOG_LEVEL LV_LOG_LEVEL_NONE

/* ─── 其他 ─── */
#define LV_TICK_CUSTOM 1
#define LV_TICK_CUSTOM_INCLUDE "Arduino.h"
#define LV_TICK_CUSTOM_SYS_TIME_EXPR (millis())

/* 输入设备 */
#define LV_INDEV_USE_DRAG 0
#define LV_INDEV_USE_KEYPAD 1

/* 动画 (lv_spinner 需要) */
#define LV_USE_ANIMATION 1
#define LV_USE_TRANSITION 0
