/**
 * 学而思小喵掌机 —— 硬件测试程序 (XiaoMiao Console Test Suite)
 * ============================================================
 * 驱动 屏幕 · 按键 · 蜂鸣器 · 光线传感器
 *
 * 硬件参考: https://github.com/pysn2012/xueersi-xiaomiao
 *
 * 功能:
 *   - 展示大气美观的 UI 界面
 *   - 检测 6 个按键 (↑↓←→ + A/B)
 *   - 蜂鸣器发声 (按键反馈)
 *   - 光线传感器 (ADC 光强显示)
 */

#include <Arduino.h>
#include <TFT_eSPI.h>
#include <SPI.h>

// ============================================================
//  PSRAM 检测 (ESP32-WROVER-B 自带 8MB)
// ============================================================
#if defined(BOARD_HAS_PSRAM)
  #ifdef __cplusplus
    extern "C" {
  #endif
    uint32_t esp_spiram_get_size(void);   // 返回 PSRAM 字节数
  #ifdef __cplusplus
    }
  #endif
#endif

// ============================================================
//  引脚定义
// ============================================================
// 按键 (全部上拉, 按下为 LOW)
#define BTN_UP      2
#define BTN_DOWN    13
#define BTN_LEFT    27
#define BTN_RIGHT   35
#define BTN_A       34
#define BTN_B       12

// 蜂鸣器 (无源, PWM 驱动)
#define BUZZER_PIN  14

// 光线传感器 (ADC1_CH0)
#define LIGHT_SENSOR 36
// 热敏电阻 (ADC1_CH3)
#define TEMP_SENSOR  39

#define BTN_PRESSED(L)  (digitalRead(L) == LOW)

// ============================================================
//  显示对象
// ============================================================
TFT_eSPI      tft = TFT_eSPI();
TFT_eSprite   spr = TFT_eSprite(&tft);   // 全屏缓冲, 无闪烁

#define SCR_W   160
#define SCR_H   128

// ============================================================
//  调色板 (暗色奢金风 —— 大气)
// ============================================================
// clang-format off
// 基础色
#define C_BLACK       0x0000
#define C_BG          0x0008   // 极深蓝黑
#define C_WHITE       0xFFFF
#define C_GRAY        0x8410
#define C_DKGRAY      0x4208
#define C_LTGRAY      0xCDF7

// 金色系
#define C_GOLD        0xFEA0
#define C_GOLD_LIGHT  0xFE40
#define C_GOLD_DARK   0x94A0
#define C_GOLD_SHADOW 0x52A0

// 强调色
#define C_CYAN        0x07FF
#define C_TEAL        0x04AF
#define C_MINT        0x97F0
#define C_CORAL       0xFA8E
#define C_SKYBLUE     0x5D9F
#define C_LAVENDER    0xCA1F

// 按键颜色
#define C_BTN_UP      0xF810   // 红
#define C_BTN_DOWN    0x07E0   // 绿
#define C_BTN_LEFT    0x319F   // 蓝
#define C_BTN_RIGHT   0xFFE0   // 黄
#define C_BTN_A       0xFD60   // 橙
#define C_BTN_B       0xA81F   // 紫
// clang-format on

// ============================================================
//  按键管理
// ============================================================
struct Button {
    uint8_t pin;         // GPIO
    uint16_t color;      // 显示颜色
    const char *name;    // 英文名
    int8_t arrow_dx[3];  // 箭头三角形顶点偏移 (x)
    int8_t arrow_dy[3];  // (y)
    bool curr;
    bool prev;
    bool pressed;    // 上升沿
    bool released;   // 下降沿
    unsigned long last_change;
    unsigned long press_time;
    uint32_t count;
};

// 箭头三角形顶点 (相对按钮中心) — 分成 x, y 各 3 顶点
// clang-format off
static const int8_t ARROW_UP_X[3]    = { 0, -5,  5};
static const int8_t ARROW_UP_Y[3]    = {-6,  3,  3};
static const int8_t ARROW_DOWN_X[3]  = { 0, -5,  5};
static const int8_t ARROW_DOWN_Y[3]  = { 6, -3, -3};
static const int8_t ARROW_LEFT_X[3]  = {-6,  3,  3};
static const int8_t ARROW_LEFT_Y[3]  = { 0, -5,  5};
static const int8_t ARROW_RIGHT_X[3] = { 6, -3, -3};
static const int8_t ARROW_RIGHT_Y[3] = { 0, -5,  5};
static const int8_t ARROW_NONE_X[3]  = { 0,  0,  0};
static const int8_t ARROW_NONE_Y[3]  = { 0,  0,  0};
// clang-format on

Button buttons[6] = {
    // clang-format off
    {BTN_UP,    C_BTN_UP,    "UP",    {ARROW_UP_X[0], ARROW_UP_X[1], ARROW_UP_X[2]},    {ARROW_UP_Y[0], ARROW_UP_Y[1], ARROW_UP_Y[2]}},
    {BTN_DOWN,  C_BTN_DOWN,  "DOWN",  {ARROW_DOWN_X[0], ARROW_DOWN_X[1], ARROW_DOWN_X[2]}, {ARROW_DOWN_Y[0], ARROW_DOWN_Y[1], ARROW_DOWN_Y[2]}},
    {BTN_LEFT,  C_BTN_LEFT,  "LEFT",  {ARROW_LEFT_X[0], ARROW_LEFT_X[1], ARROW_LEFT_X[2]}, {ARROW_LEFT_Y[0], ARROW_LEFT_Y[1], ARROW_LEFT_Y[2]}},
    {BTN_RIGHT, C_BTN_RIGHT, "RIGHT", {ARROW_RIGHT_X[0], ARROW_RIGHT_X[1], ARROW_RIGHT_X[2]},{ARROW_RIGHT_Y[0], ARROW_RIGHT_Y[1], ARROW_RIGHT_Y[2]}},
    {BTN_A,     C_BTN_A,     "A",     {ARROW_NONE_X[0], ARROW_NONE_X[1], ARROW_NONE_X[2]}, {ARROW_NONE_Y[0], ARROW_NONE_Y[1], ARROW_NONE_Y[2]}},
    {BTN_B,     C_BTN_B,     "B",     {ARROW_NONE_X[0], ARROW_NONE_X[1], ARROW_NONE_X[2]}, {ARROW_NONE_Y[0], ARROW_NONE_Y[1], ARROW_NONE_Y[2]}},
    // clang-format on
};

// 按钮布局 (左侧十字方向键, 右侧 B/A)
//   左侧 D-Pad:        右侧 AB:
//      [↑]
//   [←]   [→]          [B]   [A]
//      [↓]
#define BTN_W     24   // 按钮宽
#define BTN_H     24   // 按钮高
#define BTN_R     5    // 圆角半径

static const int btn_x[6] = {
    32,   // ↑ (idx 0) — D-pad 上
    32,   // ↓ (idx 1) — D-pad 下
    16,   // ← (idx 2) — D-pad 左
    48,   // → (idx 3) — D-pad 右
    136,  // A (idx 4) — 右侧靠右 (A 是确认键, 在最外侧)
    104,  // B (idx 5) — 右侧靠左
};
static const int btn_y[6] = {
    20,   // ↑
    52,   // ↓
    36,   // ←
    36,   // →
    30,   // A — 右上
    48,   // B — 左下
};

// ============================================================
//  全局状态
// ============================================================
#define SMOOTH_SHIFT 2  // 平滑采样移位数 (除 4)

int      light_raw        = 0;
int      light_pct        = 0;
int      light_display    = 0;   // 平滑后
unsigned long last_sensor_ms = 0;

// 温度
int      temp_raw         = 0;
float    temp_celsius     = 26.0f;

// 模拟时钟 (从 millis 累加)
#define CLOCK_START_HOUR  10
#define CLOCK_START_MIN   30
int      clock_hour   = CLOCK_START_HOUR;
int      clock_min    = CLOCK_START_MIN;
int      clock_sec    = 0;
unsigned long clock_base_ms = 0;

// 模拟电池 (0-100)
int      battery_level = 85;

char status_buf[24] = "READY";
unsigned long status_time = 0;

// 呼吸动画
float     breath_phase = 0.0f;

// ============================================================
//  蜂鸣器
// ============================================================
void playTone(uint16_t freq, uint16_t duration_ms, uint8_t duty = 128) {
    ledcSetup(0, freq, 8);
    ledcAttachPin(BUZZER_PIN, 0);
    ledcWrite(0, duty);
    delay(duration_ms);
    ledcWrite(0, 0);
    ledcDetachPin(BUZZER_PIN);
}

// 按键音效 — 每个键不同音高
void playKeySound(int idx) {
    const uint16_t tones[] = {523, 587, 659, 698, 784, 880};
    playTone(tones[idx % 6], 50, 100);
}

// 启动旋律
void playBootMelody() {
    playTone(659, 80, 100);  // E5
    delay(90);
    playTone(784, 80, 100);  // G5
    delay(90);
    playTone(1047, 120, 100); // C6
}

// ============================================================
//  按键扫描 (含去抖)
// ============================================================
void scanButtons() {
    unsigned long now = millis();
    for (int i = 0; i < 6; i++) {
        bool val = BTN_PRESSED(buttons[i].pin);
        buttons[i].pressed  = false;
        buttons[i].released = false;

        if (val != buttons[i].curr) {
            if (now - buttons[i].last_change > 15) {  // 15ms 去抖
                buttons[i].prev   = buttons[i].curr;
                buttons[i].curr   = val;
                buttons[i].last_change = now;
                buttons[i].pressed  = ( val && !buttons[i].prev);
                buttons[i].released = (!val &&  buttons[i].prev);

                if (buttons[i].pressed) {
                    buttons[i].count++;
                    buttons[i].press_time = now;
                }
            }
        }
    }
}

// ============================================================
//  传感器读取
// ============================================================
void readLightSensor() {
    light_raw = analogRead(LIGHT_SENSOR);
    // ADC 12bit → 0~100%
    int pct = constrain(map(light_raw, 0, 4095, 0, 100), 0, 100);
    light_pct = pct;
    // 指数平滑
    light_display = (light_display * 3 + light_pct) >> SMOOTH_SHIFT;
}

void readTemperature() {
    temp_raw = analogRead(TEMP_SENSOR);
    // NTC 热敏电阻粗略换算 (未经校准, 仅演示)
    // ADC 值范围 0-4095, 温度越高 NTC 阻值越低 → ADC 越低
    // 在 25°C 左右 ADC≈2000; 每 ±1°C 变化约 ±25-30 LSB
    float v = temp_raw / 4095.0f * 3.3f;
    // 近似: 25°C 时 Vout≈1.5V (10k NTC + 10k 分压)
    float t = 25.0f + (1.5f - v) * 18.0f;
    // 平滑
    temp_celsius = temp_celsius * 0.85f + t * 0.15f;
}

// ---- 模拟时钟 (基于 millis 递增) ----
void updateClock() {
    unsigned long elapsed = (millis() - clock_base_ms) / 1000;
    int total_sec = CLOCK_START_HOUR * 3600 + CLOCK_START_MIN * 60;
    total_sec = (total_sec + (int)(elapsed % 86400UL)) % 86400;
    clock_hour = total_sec / 3600;
    clock_min  = (total_sec % 3600) / 60;
    clock_sec  = total_sec % 60;

    // 电池: 缓慢波动 (每 10 秒变一次)
    unsigned long s = elapsed % 600;
    if (s < 300) battery_level = 85 - s / 30;
    else         battery_level = 75 + (s - 300) / 30;
}

// ============================================================
//  绘制 — 各 UI 组件
// ============================================================

// ---- 顶部时钟状态栏 ----
void drawTopBar() {
    // 背景
    spr.fillRect(0, 0, SCR_W, 16, C_BG);
    spr.drawFastHLine(0, 0, SCR_W, C_GOLD_DARK);           // 上金线
    spr.drawFastHLine(0, 16, SCR_W, C_DKGRAY);              // 下分界

    // 时间 (居中, font 2)
    char time_str[12];
    snprintf(time_str, sizeof(time_str), "%02d:%02d:%02d", clock_hour, clock_min, clock_sec);
    spr.setTextSize(1);
    spr.setTextFont(2);
    spr.setTextColor(C_WHITE);
    spr.drawString(time_str, 36, 2);

    // 电池图标 (右侧)
    int bat_x = SCR_W - 24, bat_y = 3, bat_w = 18, bat_h = 10;
    // 外壳
    spr.drawRect(bat_x, bat_y, bat_w, bat_h, C_GOLD_DARK);
    // 正极头
    spr.fillRect(bat_x + bat_w, bat_y + 3, 3, bat_h - 6, C_GOLD_DARK);
    // 电量格 (0-4 格)
    int segs = (battery_level + 12) / 25;  // 0-4
    if (segs > 4) segs = 4;
    uint16_t bat_color = (battery_level > 20) ? C_MINT : C_CORAL;
    for (int i = 0; i < segs; i++) {
        spr.fillRect(bat_x + 2 + i * 4, bat_y + 2, 3, bat_h - 4, bat_color);
    }
    // 日期 (电池左侧)
    spr.setTextFont(1);
    spr.setTextColor(C_WHITE);
    spr.drawString("07/21", bat_x - 42, 4);
}

// ---- 绘制单个按键 ----
void drawButton(int idx, bool pressed) {
    int x  = btn_x[idx];
    int y  = btn_y[idx];
    int cx = x + BTN_W / 2;   // 中心
    int cy = y + BTN_H / 2;
    uint16_t color = buttons[idx].color;

    if (pressed) {
        // === 按下状态：填充 + 发光 ===
        // 外发光晕
        for (int r = BTN_R + 2; r < BTN_R + 8; r++) {
            uint8_t a = map(r, BTN_R + 2, BTN_R + 7, 60, 5);
            spr.drawRoundRect(x - (r - BTN_R), y - (r - BTN_R),
                              BTN_W + (r - BTN_R) * 2, BTN_H + (r - BTN_R) * 2,
                              r, tft.alphaBlend(a, color, C_BLACK));
        }
        // 实心按钮
        spr.fillRoundRect(x, y, BTN_W, BTN_H, BTN_R, color);
        // 高光 (上内缘)
        spr.fillRoundRect(x + 2, y + 2, BTN_W - 4, BTN_H / 2 - 2, BTN_R - 1,
                          tft.alphaBlend(60, C_WHITE, color));
        // 白色边框
        spr.drawRoundRect(x, y, BTN_W, BTN_H, BTN_R, C_WHITE);

        // 箭头 / 文字 (白色)
        spr.setTextColor(C_WHITE);
    } else {
        // === 释放状态：半透明边框 ===
        spr.drawRoundRect(x, y, BTN_W, BTN_H, BTN_R,
                          tft.alphaBlend(140, color, C_DKGRAY));
        spr.setTextColor(tft.alphaBlend(160, color, C_GRAY));
    }

    // 绘制箭头或字母
    int8_t *dx = buttons[idx].arrow_dx;
    int8_t *dy = buttons[idx].arrow_dy;
    bool is_text = (dx[0] == 0 && dx[1] == 0 && dx[2] == 0
                 && dy[0] == 0 && dy[1] == 0 && dy[2] == 0);

    if (is_text) {
        // A / B 字母
        uint16_t text_col = pressed ? C_WHITE : tft.alphaBlend(140, color, C_GRAY);
        spr.setTextColor(text_col);
        spr.setTextSize(1);
        spr.setTextFont(2);
        int tw = spr.textWidth(buttons[idx].name);
        spr.drawString(buttons[idx].name, cx - tw / 2, cy - 8);
    } else {
        // 方向键三角形
        uint16_t tri_color = pressed ? C_WHITE : tft.alphaBlend(160, color, C_GRAY);
        spr.fillTriangle(cx + dx[0], cy + dy[0],
                         cx + dx[1], cy + dy[1],
                         cx + dx[2], cy + dy[2],
                         tri_color);
    }
}

// ---- 按键区域 ----
void drawButtonSection() {
    // 分区标签
    spr.setTextFont(1);
    spr.setTextColor(C_WHITE);
    spr.drawString("DPAD", 4, 18);
    spr.drawString("AB", 100, 18);

    // 绘制所有按键 (含按下光晕)
    for (int i = 0; i < 6; i++) {
        drawButton(i, buttons[i].curr);
    }

    // ── D-Pad 十字连接线 ──
    uint16_t dim = tft.alphaBlend(50, C_GOLD_DARK, C_BLACK);
    int cx[4], cy[4];
    for (int i = 0; i < 4; i++) {
        cx[i] = btn_x[i] + BTN_W / 2;
        cy[i] = btn_y[i] + BTN_H / 2;
    }
    // 竖线: ↑ 下边 → ↓ 上边
    int up_bot = btn_y[0] + BTN_H;
    int down_top = btn_y[1];
    spr.drawFastVLine(cx[0], up_bot, down_top - up_bot, dim);
    // 横线: ← 右边 → → 左边
    int left_rit = btn_x[2] + BTN_W;
    int right_lef = btn_x[3];
    spr.drawFastHLine(left_rit, cy[2], right_lef - left_rit, dim);
}

// ---- 底部传感条 (温度左 + 光强右) ----
void drawSensorBar() {
    // 上分界线
    spr.drawFastHLine(2, 82, SCR_W - 4, C_DKGRAY);

    int sy = 86;  // 传感条 Y

    // === 左侧: 温度 ===
    spr.setTextFont(1);
    spr.setTextColor(C_WHITE);
    spr.drawString("TEMP", 4, sy);

    // 温度数值 (font 2, 大号)
    int t = (int)(temp_celsius + 0.5f);
    char tmp[8];
    snprintf(tmp, sizeof(tmp), "%d", t);
    spr.setTextFont(2);
    spr.setTextColor(C_CORAL);
    spr.drawString(tmp, 36, sy - 1);

    // °C 小标 (font 1)
    spr.setTextFont(1);
    spr.setTextColor(C_WHITE);
    spr.drawString("C", 52, sy + 3);

    // 温度小图标 (圆圈)
    spr.fillCircle(28, sy + 6, 3, C_CORAL);
    spr.drawCircle(28, sy + 6, 4, tft.alphaBlend(100, C_CORAL, C_BLACK));

    // === 右侧: 光强进度条 ===
    int bar_x = 72, bar_y = sy, bar_w = 76, bar_h = 12;
    spr.fillRoundRect(bar_x, bar_y, bar_w, bar_h, 4, C_DKGRAY);

    // 填充
    int fill_w = ((bar_w - 4) * constrain(light_display, 0, 100)) / 100;
    if (fill_w > 0) {
        uint16_t bar_color;
        if      (light_display > 70) bar_color = C_GOLD;
        else if (light_display > 30) bar_color = C_MINT;
        else                         bar_color = C_CYAN;
        spr.fillRoundRect(bar_x + 2, bar_y + 2, fill_w, bar_h - 4, 3, bar_color);
        // 高光
        spr.fillRoundRect(bar_x + 2, bar_y + 2, fill_w, (bar_h - 4) / 2, 2,
                          tft.alphaBlend(40, C_WHITE, bar_color));
    }

    // 百分比
    char pct[8];
    snprintf(pct, sizeof(pct), "%3d%%", constrain(light_display, 0, 100));
    spr.setTextFont(1);
    spr.setTextColor(C_WHITE);
    spr.drawString(pct, bar_x + bar_w - 24, bar_y + 2);

    // 太阳图标 (光强指示)
    uint16_t sun_col = (light_display > 50) ? C_GOLD : C_GRAY;
    int sun_cx = bar_x - 6, sun_cy = sy + 6;
    spr.fillCircle(sun_cx, sun_cy, 3, sun_col);
    for (int r = 5; r <= 8; r += 2) {
        spr.drawCircle(sun_cx, sun_cy, r,
                       tft.alphaBlend(map(r, 5, 8, 80, 20), sun_col, C_BLACK));
    }
}

// ---- 底部状态栏 ----
void drawFooter() {
    spr.drawFastHLine(2, 100, SCR_W - 4, C_DKGRAY);

    // 版本
    spr.setTextFont(1);
    spr.setTextColor(C_GOLD);
    spr.drawString("v1.0", 4, 104);

    // 状态文字
    spr.setTextColor(C_CYAN);
    spr.drawString(status_buf, 34, 104);

    // 按键计数总计
    uint32_t total = 0;
    for (int i = 0; i < 6; i++) total += buttons[i].count;
    char tmp[16];
    snprintf(tmp, sizeof(tmp), "CNT:%lu", total);
    spr.setTextColor(C_LTGRAY);
    spr.drawString(tmp, SCR_W - 4 - 48, 104);
}

// ---- 按键涟漪动画 (叠加绘制) ----
void drawPressRipple(int idx) {
    uint16_t color = buttons[idx].color;
    int cx = btn_x[idx] + BTN_W / 2;
    int cy = btn_y[idx] + BTN_H / 2;

    for (int r = BTN_W / 2 + 2; r <= BTN_W / 2 + 14; r += 3) {
        uint8_t a = map(r, BTN_W / 2 + 2, BTN_W / 2 + 14, 180, 0);
        spr.drawCircle(cx, cy, r, tft.alphaBlend(a, color, C_BLACK));
    }
}

// ---- 全屏渲染 ----
void renderFrame() {
    spr.fillSprite(C_BLACK);
    drawTopBar();
    drawButtonSection();
    drawSensorBar();
    drawFooter();

    // 按键涟漪 (刚按下的键)
    for (int i = 0; i < 6; i++) {
        if (buttons[i].pressed) {
            drawPressRipple(i);
        }
    }

    spr.pushSprite(0, 0);
}

// ============================================================
//  启动动画
// ============================================================
void bootAnimation() {
    // ---- Phase 1: 星空渐变 ----
    spr.fillSprite(C_BLACK);
    // 渐变横纹 (从下到上变亮)
    for (int y = 0; y < SCR_H; y++) {
        uint8_t a = map(y, 0, SCR_H, 10, 40);
        spr.drawFastHLine(0, y, SCR_W, tft.alphaBlend(a, C_BG, C_BLACK));
    }
    // 星星
    for (int i = 0; i < 20; i++) {
        int sx = (i * 37 + 13) % SCR_W;
        int sy = (i * 53 + 7) % SCR_H;
        spr.drawPixel(sx, sy, tft.alphaBlend(120 + (i % 3) * 40, C_WHITE, C_BLACK));
    }
    spr.pushSprite(0, 0);
    delay(200);

    // ---- Phase 2: 大标题淡入 ----
    for (int step = 0; step <= 255; step += 15) {
        spr.fillSprite(C_BLACK);
        // 星星
        for (int i = 0; i < 20; i++) {
            int sx = (i * 37 + 13) % SCR_W;
            int sy = (i * 53 + 7) % SCR_H;
            spr.drawPixel(sx, sy, tft.alphaBlend(120 + (i % 3) * 40, C_WHITE, C_BLACK));
        }
        // 大字 (GLCD font 4 = 26px 高)
        uint16_t col = tft.alphaBlend(step, C_GOLD, C_BLACK);
        spr.setTextColor(col);
        spr.drawCentreString("XIAOMIAO", SCR_W / 2, 26, 4);
        // 副标题
        if (step > 100) {
            uint16_t col2 = tft.alphaBlend(map(step, 100, 255, 0, 200), C_WHITE, C_BLACK);
            spr.setTextColor(col2);
            spr.drawCentreString("ESP32 GAME CONSOLE", SCR_W / 2, 62, 1);
        }
        // 小字
        if (step > 180) {
            uint16_t col3 = tft.alphaBlend(map(step, 180, 255, 0, 120), C_CYAN, C_BLACK);
            spr.setTextColor(col3);
            spr.drawCentreString("HARDWARE TEST", SCR_W / 2, 82, 1);
        }
        spr.pushSprite(0, 0);
        delay(30);
    }

    delay(400);

    // ---- Phase 3: 画面切换 (竖帘展开) ----
    for (int y = 0; y <= SCR_H; y += 2) {
        spr.fillSprite(C_BLACK);
        drawTopBar();
        drawButtonSection();
        drawSensorBar();
        drawFooter();
        // 只显示上半部分 (遮罩下半)
        spr.fillRect(0, y, SCR_W, SCR_H - y, C_BLACK);
        spr.pushSprite(0, 0);
        delay(10);
    }

    // 最终完整画面
    renderFrame();
}

// ============================================================
//  Arduino 入口
// ============================================================
void setup() {
    Serial.begin(115200);
    Serial.println();
    Serial.println(F("========================================"));
    Serial.println(F(" 小喵掌机 XiaoMiao Console Test v1.0"));
    Serial.println(F(" Hardware: ESP32 + ST7735 + 6Key + Buzzer"));
    Serial.println(F(" Reference: pysn2012/xueersi-xiaomiao"));
    Serial.println(F("========================================"));

    // 按键初始化
    pinMode(BTN_UP,    INPUT_PULLUP);
    pinMode(BTN_DOWN,  INPUT_PULLUP);
    pinMode(BTN_LEFT,  INPUT_PULLUP);
    pinMode(BTN_RIGHT, INPUT_PULLUP);
    pinMode(BTN_A,     INPUT_PULLUP);
    pinMode(BTN_B,     INPUT_PULLUP);

    // 蜂鸣器
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(BUZZER_PIN, LOW);

    // 光线传感器
    pinMode(LIGHT_SENSOR, INPUT);
    // 热敏电阻
    pinMode(TEMP_SENSOR, INPUT);

    // 时钟基准 (开机时刻)
    clock_base_ms = millis();

    // ---- 屏幕初始化 ----
    tft.init();
    // Rotation 3 → MADCTL = 0x60 (MV|MX|RGB), matching the MicroPython
    // driver's landscape mode. Rotations 0/1 use 0xC0/0xA0 which
    // mis-map the coordinate axes and cause diagonal stretching.
    tft.setRotation(3);         // 横屏 160×128
    tft.fillScreen(C_BLACK);
    tft.setTextColor(C_WHITE);
    tft.setTextSize(1);
    tft.setTextFont(1);

    // 触发字体系统初始化（必须渲染一次文字才能激活字体）
    tft.setCursor(0, 0);
    tft.print(" ");

    // 全屏精灵
    spr.createSprite(SCR_W, SCR_H);

    Serial.println(F("Display: ST7735 @ 160x128 (landscape)"));
    Serial.print(F("  TFT driver: "));
    #if defined (ST7735_REDTAB)
      Serial.println(F("REDTAB (colstart=0, rowstart=0)"));
    #elif defined (ST7735_GREENTAB)
      Serial.println(F("GREENTAB (colstart=2, rowstart=1)"));
    #else
      Serial.println(F("unknown tab"));
    #endif
    Serial.print(F("  Color order: "));
    #if (TFT_RGB_ORDER == 1)
      Serial.println(F("RGB"));
    #else
      Serial.println(F("BGR"));
    #endif
    Serial.println(F("System starting..."));

    // PSRAM 检测
    #if defined(BOARD_HAS_PSRAM)
      size_t psram_size = esp_spiram_get_size();
      Serial.print(F("PSRAM: "));
      Serial.print(psram_size / 1024 / 1024);
      Serial.println(F(" MB detected"));
      if (psram_size == 0) {
        Serial.println(F("WARNING: PSRAM enabled but size=0!"));
      }
    #else
      Serial.println(F("PSRAM: not enabled (add board_build.psram = enable)"));
    #endif

    // ---- 开机动画 ----
    playBootMelody();
    bootAnimation();

    Serial.println(F("Ready. Press any button to test."));
}

void loop() {
    unsigned long now = millis();

    // 1. 扫描按键
    scanButtons();

    // 2. 更新模拟时钟 (每帧)
    updateClock();

    // 3. 读取传感器 (每 250ms)
    if (now - last_sensor_ms > 250) {
        last_sensor_ms = now;
        readLightSensor();
        readTemperature();
    }

    // 4. 处理按键事件
    for (int i = 0; i < 6; i++) {
        if (buttons[i].pressed) {
            // 串口日志
            Serial.printf("[BTN] %s #%lu\n", buttons[i].name, buttons[i].count);
            // 音效
            playKeySound(i);
            // 状态栏
            snprintf(status_buf, sizeof(status_buf), "%s #%lu", buttons[i].name, buttons[i].count);
            status_time = now;
        }
    }

    // 5. 状态超时复位
    if (now - status_time > 2000) {
        snprintf(status_buf, sizeof(status_buf), "Press any key");
    }

    // 6. 绘制
    renderFrame();

    // 7. 帧率控制
    delay(15);  // ~60fps
}
