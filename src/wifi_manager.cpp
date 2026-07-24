/**
 * wifi_manager.c - Wi-Fi 凭据管理与自动连接实现
 */
#include "wifi_manager.h"
#include <Preferences.h>

static const char *PREF_NAMESPACE = "wifi";
static const char *KEY_SSID = "ssid";
static const char *KEY_PASS = "pass";

bool wifi_manager_has_credentials(void)
{
    Preferences pref;
    pref.begin(PREF_NAMESPACE, true);
    bool has = pref.isKey(KEY_SSID);
    pref.end();
    return has;
}

void wifi_manager_save_credentials(const char *ssid, const char *password)
{
    Preferences pref;
    pref.begin(PREF_NAMESPACE, false);
    pref.putString(KEY_SSID, ssid);
    pref.putString(KEY_PASS, password);
    pref.end();
    Serial.printf("[WIFI] Credentials saved: \"%s\"\n", ssid);
}

String wifi_manager_get_ssid(void)
{
    Preferences pref;
    pref.begin(PREF_NAMESPACE, true);
    String ssid = pref.getString(KEY_SSID, "");
    pref.end();
    return ssid;
}

String wifi_manager_get_password(void)
{
    Preferences pref;
    pref.begin(PREF_NAMESPACE, true);
    String pass = pref.getString(KEY_PASS, "");
    pref.end();
    return pass;
}

bool wifi_manager_auto_connect(unsigned long timeout_ms)
{
    if (!wifi_manager_has_credentials()) {
        Serial.println("[WIFI] No saved credentials");
        return false;
    }

    String ssid = wifi_manager_get_ssid();
    String pass = wifi_manager_get_password();

    if (ssid.length() == 0) {
        Serial.println("[WIFI] Empty SSID in storage");
        return false;
    }

    Serial.printf("[WIFI] Auto-connecting to \"%s\"...\n", ssid.c_str());

    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pass.c_str());

    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < timeout_ms) {
        delay(100);
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WIFI] Auto-connected! IP: %s\n",
                      WiFi.localIP().toString().c_str());
        return true;
    }

    Serial.println("[WIFI] Auto-connect failed");
    WiFi.disconnect(true, true);
    return false;
}

void wifi_manager_clear_credentials(void)
{
    Preferences pref;
    pref.begin(PREF_NAMESPACE, false);
    pref.remove(KEY_SSID);
    pref.remove(KEY_PASS);
    pref.end();
    Serial.println("[WIFI] Credentials cleared");
}
