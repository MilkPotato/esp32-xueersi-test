// ============================================================
//  TFT_eSPI - User Setup for 学而思小喵掌机 (XiaoMiao Console)
//  Display: ST7735 128x160 via SPI2 (shared with SD card)
//  Pin mapping based on hardware open-source:
//    github.com/pysn2012/xueersi-xiaomiao
// ============================================================
#pragma once

// Mark setup as loaded – prevents library from loading defaults
#define USER_SETUP_LOADED 1

// ─── Display driver ──────────────────────────────────────────
#define ST7735_DRIVER      1

// ─── Resolution (native portrait) ────────────────────────────
#define TFT_WIDTH   128
#define TFT_HEIGHT  160

// ─── Display variant ─────────────────────────────────────────
// REDTAB — no column/row offset (x_start=0, y_start=0).
// This matches the MicroPython driver used in the original firmware.
// DO NOT use GREENTAB (offsets 2,1) — it shifts and skews the image.
#define ST7735_REDTAB      1

// ─── SPI pin mapping ─────────────────────────────────────────
#define TFT_CS    5
#define TFT_DC    4
#define TFT_RST   19          // shared with SD card MISO (no conflict, CS selects)
#define TFT_MOSI  23          // shared with SD card MOSI
#define TFT_SCLK  18          // shared with SD card SCK
#define TFT_MISO  -1          // display doesn't use MISO (SD card has its own CS)

// ─── Backlight ───────────────────────────────────────────────
// No backlight control GPIO – wired always-on in hardware.
// #define TFT_BL   -1

// ─── SPI clock speed ─────────────────────────────────────────
#define SPI_FREQUENCY       40000000   // 40 MHz
#define SPI_READ_FREQUENCY   20000000   // 20 MHz
#define SPI_TOUCH_FREQUENCY   2500000   // 2.5 MHz

// ─── Fonts to load ───────────────────────────────────────────
#define LOAD_GLCD              // Font 1 (GLCD 5x7 ~1.8KB)
#define LOAD_FONT2             // Font 2 (~3.5KB)
// #define LOAD_FONT4           // Font 4 (26px large)

// ─── Color / orientation tweaks ──────────────────────────────
// Force RGB (not BGR). REDTAB's default is BGR without this flag.
// Use integer 1, NOT "TFT_RGB" (which is 0x00 and fails the ==1 check).
#define TFT_RGB_ORDER 1
