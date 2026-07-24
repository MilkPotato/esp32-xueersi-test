/**
 * softap_server.c - SoftAP + HTTP 配网服务器实现
 *
 * 热点: miaomiao (开放网络, 无密码)
 * 流程:
 *   手机连 miaomiao → 访问 192.168.4.1 → 提交 Wi-Fi 凭证
 *   → 掌机扫描 → 尝试连接 → 保存凭据 → 成功/失败
 */
#include "softap_server.h"
#include "wifi_manager.h"
#include "pages/page_wifi.h"
#include <Arduino.h>
#include <WiFi.h>
#include <esp_http_server.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>

/* ========== 配置 ========== */
#define SOFTAP_SSID      "miaomiao"
#define SOFTAP_CHANNEL   1
#define MAX_CLIENTS      1
#define WIFI_TIMEOUT_MS  15000

/* ========== 全局状态 ========== */
static httpd_handle_t  server          = NULL;
static prov_state_t    prov_state      = PROV_WAITING;
static char            target_ssid[64]  = {0};
static char            target_pass[64]  = {0};
static char            connected_ip[16] = {0};
static volatile bool   pending_connect  = false;
static bool            credentials_saved = false;

/* ========== URL 解码 ========== */
static void url_decode(char *str)
{
    char *src = str, *dst = str;
    while (*src) {
        if (*src == '+') { *dst++ = ' '; src++; }
        else if (*src == '%' && *(src+1) && *(src+2)) {
            char hex[3] = {src[1], src[2], 0};
            *dst++ = (char)strtol(hex, NULL, 16);
            src += 3;
        } else { *dst++ = *src++; }
    }
    *dst = '\0';
}

/* ========== 静态资源：配网 HTML 页面 ========== */
static const char PROGMEM HTML_PAGE[] =
"<!DOCTYPE html>"
"<html lang='en'>"
"<head>"
"<meta charset='UTF-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1,user-scalable=no'>"
"<title>miaomiao Wi-Fi Config</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0}"
"body{background:#1a1a2e;color:#eee;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Roboto,sans-serif;"
"min-height:100vh;display:flex;flex-direction:column;align-items:center;padding:16px}"
".container{max-width:400px;width:100%}"
"h1{font-size:20px;font-weight:600;text-align:center;margin:24px 0 8px;color:#d4af37}"
".subtitle{text-align:center;color:#888;font-size:13px;margin-bottom:20px}"
".card{background:#16213e;border-radius:12px;padding:20px;margin-bottom:16px}"
"label{display:block;font-size:13px;color:#bbb;margin-bottom:6px;font-weight:500}"
"select,input[type=password]{width:100%%;padding:12px 14px;background:#0f3460;"
"border:1px solid #1a4a7a;border-radius:8px;color:#fff;font-size:15px;outline:none}"
"select option{background:#0f3460;color:#fff}"
".btn{width:100%%;padding:14px;border:none;border-radius:8px;font-size:16px;"
"font-weight:600;cursor:pointer;background:#d4af37;color:#1a1a2e}"
".btn:active{opacity:.8}"
".footer{text-align:center;font-size:11px;color:#555;margin-top:16px}"
".note{text-align:center;font-size:12px;color:#aaa;margin-top:8px}"
"</style>"
"</head>"
"<body>"
"<div class='container'>"
"<h1>&#9881; miaomiao</h1>"
"<p class='subtitle'>Wi-Fi Setup for Xueersi Console</p>"
"<div class='card'>"
"<form id='form' action='/connect' method='post'>"
"<label for='ssid'>Wi-Fi Name (SSID)</label>"
"<select id='ssid' name='ssid' required>"
"%s"
"</select>"
"<div style='height:16px'></div>"
"<label for='password'>Password</label>"
"<input type='password' id='password' name='password' placeholder='Enter password'>"
"<div style='height:20px'></div>"
"<button class='btn' type='submit'>&#9889; Connect</button>"
"</form>"
"</div>"
"<p class='note'>Hotspot: miaomiao (no password)</p>"
"</div>"
"</body>"
"</html>";

/** 结果页面 */
static const char HTML_RESULT[] =
"<!DOCTYPE html>"
"<html lang='en'>"
"<head>"
"<meta charset='UTF-8'>"
"<meta name='viewport' content='width=device-width,initial-scale=1'>"
"<meta http-equiv='refresh' content='2'>"
"<title>miaomiao</title>"
"<style>"
"*{box-sizing:border-box;margin:0;padding:0}"
"body{background:#1a1a2e;color:#eee;font-family:sans-serif;display:flex;"
"flex-direction:column;align-items:center;padding:32px}"
".card{background:#16213e;border-radius:12px;padding:24px;max-width:360px;width:100%%;text-align:center}"
"h2{color:#d4af37;margin-bottom:12px}"
".msg{font-size:16px;margin:12px 0;padding:12px;border-radius:8px}"
".st_connect{background:#0f3460;color:#f0ad4e}"
".st_done{background:#1a3a1e;color:#5cb85c}"
".st_fail{background:#3a1a1e;color:#d9534f}"
".ip{font-size:14px;color:#aaa;margin-top:8px}"
"</style>"
"</head>"
"<body>"
"<div class='card'>"
"<h2>&#9881; miaomiao</h2>"
"<div class='msg st_%s'>%s</div>"
"%s"
"</div>"
"</body>"
"</html>";

/* ========== HTTP Handlers ========== */

/** GET / — 配网页面（含 Wi-Fi 列表） */
static esp_err_t root_get_handler(httpd_req_t *req)
{
    int n = WiFi.scanNetworks();
    if (n < 0) n = 0;

    char *options = (char *)calloc(1, 2048);
    if (!options) { httpd_resp_send_500(req); return ESP_FAIL; }

    size_t pos = 0;
    pos += snprintf(options + pos, 2048 - pos,
        "<option value='' disabled selected>-- Select Network --</option>");

    for (int i = 0; i < n && pos < 2048 - 128; i++) {
        String ssid = WiFi.SSID(i);
        int32_t rssi = WiFi.RSSI(i);
        uint8_t enc = WiFi.encryptionType(i);
        if (ssid.length() == 0) continue;
        const char *lock = (enc == WIFI_AUTH_OPEN) ? "" : " &#x1F512;";
        pos += snprintf(options + pos, 2048 - pos,
            "<option value='%s'>%s [%ddBm]%s</option>",
            ssid.c_str(), ssid.c_str(), rssi, lock);
    }
    pos += snprintf(options + pos, 2048 - pos,
        "<option value='__other__'>-- Manual Entry --</option>");

    char *page = (char *)calloc(1, 4096);
    if (!page) { free(options); httpd_resp_send_500(req); return ESP_FAIL; }

    snprintf(page, 4096, HTML_PAGE, options);
    free(options);

    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_send(req, page, strlen(page));
    free(page);
    return ESP_OK;
}

/** POST /connect — 接收 Wi-Fi 凭证 */
static esp_err_t connect_post_handler(httpd_req_t *req)
{
    char buf[256] = {0};  /* 减小栈使用 */
    int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
    if (ret <= 0) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "No data");
        return ESP_FAIL;
    }
    buf[ret] = '\0';

    char ssid[64] = {0}, password[64] = {0};
    char *p = strstr(buf, "ssid=");
    if (p) {
        p += 5;
        char *e = strchr(p, '&');
        if (!e) e = p + strlen(p);
        size_t len = (e - p < 63) ? (e - p) : 63;
        memcpy(ssid, p, len); ssid[len] = '\0';
        url_decode(ssid);
    }
    p = strstr(buf, "password=");
    if (p) {
        p += 9;
        char *e = strchr(p, '&');
        if (!e) e = p + strlen(p);
        size_t len = (e - p < 63) ? (e - p) : 63;
        memcpy(password, p, len); password[len] = '\0';
        url_decode(password);
    }

    if (strlen(ssid) == 0 || strcmp(ssid, "__other__") == 0) {
        httpd_resp_sendstr(req, "SSID is required");
        return ESP_OK;
    }

    Serial.printf("[SOFTAP] Got credentials: \"%s\" (%d chars)\n",
                  ssid, strlen(password));

    /* 保存到 NVS + 全局变量 */
    strncpy(target_ssid, ssid, sizeof(target_ssid) - 1);
    strncpy(target_pass, password, sizeof(target_pass) - 1);
    wifi_manager_save_credentials(target_ssid, target_pass);
    credentials_saved = true;
    pending_connect = true;

    char *page = (char *)malloc(1024);
    if (!page) { httpd_resp_send_500(req); return ESP_FAIL; }
    snprintf(page, 1024, HTML_RESULT,
             "connect", "Connecting...",
             "<div class='ip'>connecting...</div>");
    httpd_resp_set_type(req, "text/html; charset=utf-8");
    httpd_resp_send(req, page, strlen(page));
    free(page);
    return ESP_OK;
}

/* ========== Wi-Fi 连接 ========== */
static void do_wifi_connect(void)
{
    Serial.printf("[SOFTAP] Connecting to \"%s\"...\n", target_ssid);
    WiFi.mode(WIFI_STA);
    WiFi.begin(target_ssid, target_pass);
    prov_state = PROV_CONNECTING;
}

void softap_update(void)
{
    static unsigned long wifi_start_ms = 0;
    static bool          wifi_running  = false;

    if (pending_connect) {
        pending_connect = false;
        do_wifi_connect();
        wifi_start_ms = millis();
        wifi_running  = true;
    }

    if (wifi_running) {
        int st = WiFi.status();
        switch (st) {
            case WL_CONNECTED:
                wifi_running = false;
                snprintf(connected_ip, sizeof(connected_ip), "%s",
                         WiFi.localIP().toString().c_str());
                prov_state = PROV_SUCCESS;
                Serial.printf("[SOFTAP] Connected! IP: %s\n", connected_ip);
                softap_stop();
                break;

            case WL_CONNECT_FAILED:
                wifi_running = false;
                prov_state = PROV_FAILED;
                Serial.println("[SOFTAP] Wrong password / failed");
                /* 重新开启热点 + 重置 UI 为待机配网 */
                Serial.println("[WIFI] Connection failed, resetting to provisioning mode");
                softap_stop();
                softap_init();
                start_webserver();
                prov_state = PROV_WAITING;
                page_wifi_reset_to_idle();
                break;

            case WL_NO_SSID_AVAIL:
                wifi_running = false;
                prov_state = PROV_FAILED;
                Serial.println("[SOFTAP] Network not found");
                /* 重新开启热点 + 重置 UI 为待机配网 */
                Serial.println("[WIFI] Network not found, resetting to provisioning mode");
                softap_stop();
                softap_init();
                start_webserver();
                prov_state = PROV_WAITING;
                page_wifi_reset_to_idle();
                break;

            default:
                if (millis() - wifi_start_ms > WIFI_TIMEOUT_MS) {
                    wifi_running = false;
                    prov_state = PROV_FAILED;
                    Serial.println("[SOFTAP] Timeout");
                    /* 重新开启热点 + 重置 UI 为待机配网 */
                    Serial.println("[WIFI] Timeout, resetting to provisioning mode");
                    softap_stop();
                    softap_init();
                    start_webserver();
                    prov_state = PROV_WAITING;
                    page_wifi_reset_to_idle();
                }
                break;
        }
    }
}

/* ========== API ========== */

void softap_init(void)
{
    Serial.printf("[SOFTAP] Starting AP: \"%s\" (open)\n", SOFTAP_SSID);

    /* 先断开任何残留的 STA 连接，确保 AP 模式干净 */
    WiFi.disconnect(true, true);
    delay(100);

    WiFi.mode(WIFI_AP);
    delay(50);

    bool ok = WiFi.softAP(SOFTAP_SSID, NULL, SOFTAP_CHANNEL, 0, MAX_CLIENTS);
    if (!ok) {
        Serial.println("[SOFTAP] softAP() FAILED, retrying...");
        delay(200);
        WiFi.mode(WIFI_OFF);
        delay(100);
        WiFi.mode(WIFI_AP);
        delay(50);
        ok = WiFi.softAP(SOFTAP_SSID, NULL, SOFTAP_CHANNEL, 0, MAX_CLIENTS);
    }

    IPAddress ip = WiFi.softAPIP();
    Serial.printf("[SOFTAP] Started: %s, IP: %s\n",
                  ok ? "OK" : "FAILED", ip.toString().c_str());
    /* 打印 WiFi 模式确认 */
    wifi_mode_t mode = WiFi.getMode();
    Serial.printf("[SOFTAP] WiFi mode: %s\n",
                  mode == WIFI_AP ? "AP" : mode == WIFI_AP_STA ? "AP+STA" : "other");
}

void start_webserver(void)
{
    if (server) return;

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = 4;
    config.lru_purge_enable = true;
    config.stack_size = 8192;

    if (httpd_start(&server, &config) != ESP_OK) {
        Serial.println("[SOFTAP] HTTP server FAILED");
        return;
    }

    httpd_uri_t uri_root;
    memset(&uri_root, 0, sizeof(uri_root));
    uri_root.uri = "/"; uri_root.method = HTTP_GET;
    uri_root.handler = root_get_handler; uri_root.user_ctx = NULL;
    httpd_register_uri_handler(server, &uri_root);

    httpd_uri_t uri_connect;
    memset(&uri_connect, 0, sizeof(uri_connect));
    uri_connect.uri = "/connect"; uri_connect.method = HTTP_POST;
    uri_connect.handler = connect_post_handler; uri_connect.user_ctx = NULL;
    httpd_register_uri_handler(server, &uri_connect);

    Serial.printf("[SOFTAP] HTTP server ready on port %d\n", config.server_port);
}

void softap_stop(void)
{
    if (server) {
        httpd_stop(server);
        server = NULL;
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    Serial.println("[SOFTAP] Stopped");
}

prov_state_t softap_get_state(void) { return prov_state; }
const char *softap_get_ssid(void)   { return target_ssid; }
const char *softap_get_ip(void)     { return connected_ip; }
const char *softap_get_ap_ssid(void) { return SOFTAP_SSID; }

void softap_reset(void)
{
    softap_stop();
    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);
    prov_state = PROV_WAITING;
    memset(target_ssid, 0, sizeof(target_ssid));
    memset(target_pass, 0, sizeof(target_pass));
    memset(connected_ip, 0, sizeof(connected_ip));
}
