/**
 * ble_provisioning.c - BLE 辅助配网实现
 *
 * BLE GATT Server 接收 Wi-Fi 凭证，非阻塞 Wi-Fi 连接管理。
 * 使用 ESP32 Arduino BLEDevice 库。
 */
#include "ble_provisioning.h"
#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <WiFi.h>

/* ========== UUID 定义 ========== */
#define SERVICE_UUID        "0000FFFF-0000-1000-8000-00805F9B34FB"
#define SSID_CHAR_UUID      "0000FFF1-0000-1000-8000-00805F9B34FB"
#define PASSWORD_CHAR_UUID  "0000FFF2-0000-1000-8000-00805F9B34FB"
#define STATUS_CHAR_UUID    "0000FFF3-0000-1000-8000-00805F9B34FB"

#define DEVICE_NAME         "XiaoMiao-Prov"
#define WIFI_TIMEOUT_MS     15000   // 15 秒连接超时

/* ========== 全局状态 ========== */
static char pending_ssid[64]     = {0};
static char pending_password[64] = {0};
static volatile bool has_pending = false;

static prov_state_t  prov_state  = PROV_IDLE;
static char          current_ssid[32] = {0};
static char          connected_ip[16] = {0};

static BLEServer         *pServer      = NULL;
static BLECharacteristic *pStatusChar  = NULL;
static volatile bool      device_connected = false;

/* ========== 内部：状态通知 ========== */
static void notify_status(uint8_t code)
{
    if (pStatusChar && device_connected) {
        pStatusChar->setValue(&code, 1);
        pStatusChar->notify();
        Serial.printf("[PROV] Notify status: 0x%02X\n", code);
    }
}

/* ========== BLE 回调 ========== */

/** SSID 特征写入回调 */
class SSIDCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pChar) override
    {
        std::string value = pChar->getValue();
        size_t len = value.length();
        if (len > 0 && len < sizeof(pending_ssid)) {
            memcpy(pending_ssid, value.data(), len);
            pending_ssid[len] = '\0';
            Serial.printf("[PROV] Received SSID: \"%s\"\n", pending_ssid);
        }
    }
};

/** Password 特征写入回调 -> 触发配网 */
class PasswordCallbacks : public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pChar) override
    {
        std::string value = pChar->getValue();
        size_t len = value.length();
        if (len > 0 && len < sizeof(pending_password)) {
            memcpy(pending_password, value.data(), len);
            pending_password[len] = '\0';
            Serial.printf("[PROV] Received password (%d chars)\n", len);
            has_pending = true;   // 主循环检测到该标志后开始配网
        }
    }
};

/** Server 连接/断开回调 */
class ServerCallbacks : public BLEServerCallbacks {
    void onConnect(BLEServer *pSrv) override
    {
        (void)pSrv;
        device_connected = true;
        Serial.println("[PROV] Phone connected");
    }

    void onDisconnect(BLEServer *pSrv) override
    {
        (void)pSrv;
        device_connected = false;
        Serial.println("[PROV] Phone disconnected, restarting advertising");

        /* 断连后重新广播 */
        if (pServer) {
            pServer->getAdvertising()->start();
        }
    }
};

/* ========== 初始化 ========== */
void ble_provisioning_init(void)
{
    Serial.println("[PROV] Initializing BLE provisioning...");

    /* 释放经典蓝牙内存（仅用 BLE） */
    esp_bt_controller_mem_release(ESP_BT_MODE_CLASSIC_BT);

    /* 1. 初始化 BLE */
    BLEDevice::init(DEVICE_NAME);
    BLEDevice::setPower(ESP_PWR_LVL_P9);

    /* 2. 创建 Server */
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());

    /* 3. 创建 Service */
    BLEService *pService = pServer->createService(SERVICE_UUID);

    /* 4. 创建 Characteristic */
    /* SSID — Write */
    BLECharacteristic *pSSIDChar = pService->createCharacteristic(
        SSID_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE
    );
    pSSIDChar->setCallbacks(new SSIDCallbacks());

    /* Password — Write */
    BLECharacteristic *pPwdChar = pService->createCharacteristic(
        PASSWORD_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE
    );
    pPwdChar->setCallbacks(new PasswordCallbacks());

    /* Status — Notify */
    pStatusChar = pService->createCharacteristic(
        STATUS_CHAR_UUID,
        BLECharacteristic::PROPERTY_NOTIFY
    );
    pStatusChar->addDescriptor(new BLE2902());

    /* 5. 启动 Service */
    pService->start();

    /* 6. 广播 */
    BLEAdvertising *pAdvertising = pServer->getAdvertising();
    pAdvertising->addServiceUUID(SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    Serial.println("[PROV] BLE provisioning started, advertising as " DEVICE_NAME);
}

/* ========== 每帧更新（非阻塞 Wi-Fi 连接） ========== */
void ble_provisioning_update(void)
{
    static unsigned long wifi_start_ms = 0;
    static bool          wifi_running  = false;

    /* ── 检测到新凭证，启动 Wi-Fi 连接 ── */
    if (has_pending) {
        has_pending = false;

        prov_state = PROV_CONNECTING;
        notify_status(0x01);

        WiFi.mode(WIFI_STA);
        WiFi.begin(pending_ssid, pending_password);
        strncpy(current_ssid, pending_ssid, sizeof(current_ssid) - 1);
        current_ssid[sizeof(current_ssid) - 1] = '\0';

        wifi_start_ms = millis();
        wifi_running  = true;

        Serial.printf("[PROV] Connecting to \"%s\"...\n", current_ssid);
    }

    /* ── Wi-Fi 连接进行中，轮询状态 ── */
    if (wifi_running) {
        int status = WiFi.status();

        switch (status) {
            case WL_CONNECTED: {
                wifi_running = false;
                snprintf(connected_ip, sizeof(connected_ip), "%s",
                         WiFi.localIP().toString().c_str());
                prov_state = PROV_SUCCESS;
                notify_status(0x02);
                Serial.printf("[PROV] Connected! IP: %s\n", connected_ip);
                break;
            }

            case WL_NO_SSID_AVAIL: {
                wifi_running = false;
                prov_state = PROV_FAILED_NETWORK_NOT_FOUND;
                notify_status(0x04);
                Serial.println("[PROV] Network not found");
                break;
            }

            case WL_CONNECT_FAILED: {
                wifi_running = false;
                prov_state = PROV_FAILED_WRONG_PASSWORD;
                notify_status(0x03);
                Serial.println("[PROV] Wrong password");
                break;
            }

            default:
                /* WL_DISCONNECTED 等 — 仍在尝试，检查超时 */
                if (millis() - wifi_start_ms > WIFI_TIMEOUT_MS) {
                    wifi_running = false;
                    prov_state = PROV_FAILED_TIMEOUT;
                    notify_status(0x05);
                    Serial.println("[PROV] Connection timeout");
                }
                break;
        }
    }
}

/* ========== API ========== */
prov_state_t ble_provisioning_get_state(void)
{
    return prov_state;
}

const char *ble_provisioning_get_ssid(void)
{
    return current_ssid;
}

const char *ble_provisioning_get_ip(void)
{
    return connected_ip;
}

void ble_provisioning_reset(void)
{
    Serial.println("[PROV] Resetting provisioning state");

    WiFi.disconnect(true, true);
    WiFi.mode(WIFI_OFF);

    prov_state = PROV_IDLE;
    memset(current_ssid, 0, sizeof(current_ssid));
    memset(connected_ip, 0, sizeof(connected_ip));

    /* 确保 BLE 仍在广播 */
    if (pServer && !device_connected) {
        pServer->getAdvertising()->start();
    }
}
