/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

/*
 * The differences between the ESP8266 (Wemos D1 mini) and the ESP32-S2 (Lolin S2 Mini).
 */

#include <Arduino.h>

#include <NeoPixelBusLg.h>
#include <mutex>

#if defined(ESP32)
#include <ESPmDNS.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <esp32/PreferencesStorage.h>
#include <esp_mac.h>
#include <esp_system.h>
#else
#include <ESP8266WiFi.h>
#include <ESP8266WiFiMulti.h>
#include <ESP8266mDNS.h>
#include <esp8266/LittleFsFileStorage.h>
#endif

// Storage of the double reset flag. The ESP32 has no RTC user memory that survives the reset button.
#if defined(ESP32)
#define ESP_DRD_USE_EEPROM        true
#define EEPROM_SIZE               4
#define EEPROM_START              0
#define DOUBLERESETDETECTOR_DEBUG false // The debug output waits a second after each write
#else
#define ESP8266_DRD_USE_RTC       true
#define DOUBLERESETDETECTOR_DEBUG true
#endif

namespace platform {
#if defined(ESP32)
    using LedMethod = NeoSk6812Method;
    using WifiMulti = WiFiMulti;

    // WiFi, MQTT and the web server call the application from their own tasks.
    using Mutex = std::recursive_mutex;

    class ConfigStorage : public config::esp32::PreferencesStorage {
    public:
        ConfigStorage()
            : PreferencesStorage("ntellerxl") {
        }
    };

    // An NVS key has at most 15 characters.
    constexpr const char *CHECKED_IN_TOPIC_KEY = "mqtt_in_topic";
    constexpr const char *STATE_TOPIC_KEY = "mqtt_st_topic";
    constexpr const char *LUMINANCE_KEY = "display_lum";
#else
    using LedMethod = NeoEsp8266Uart1Sk6812Method;
    using WifiMulti = ESP8266WiFiMulti;

    // All callbacks run in one context.
    struct Mutex {
        void lock() {
        }
        void unlock() {
        }
    };

    using ConfigStorage = config::esp8266::LittleFsFileStorage;

    constexpr const char *CHECKED_IN_TOPIC_KEY = "mqtt_checked_in_topic";
    constexpr const char *STATE_TOPIC_KEY = "mqtt_state_topic";
    constexpr const char *LUMINANCE_KEY = "display_luminance";
#endif

    /** Returns the last three bytes of the station MAC address. */
    inline uint32_t chipId() {
#if defined(ESP32)
        uint8_t mac[6];
        esp_read_mac(mac, ESP_MAC_WIFI_STA);
        return mac[3] << 16 | mac[4] << 8 | mac[5];
#else
        return ESP.getChipId();
#endif
    }

    inline uint32_t flashSize() {
#if defined(ESP32)
        return ESP.getFlashChipSize();
#else
        return ESP.getFlashChipRealSize();
#endif
    }

    /** Returns the reset reason: text on the ESP8266, the number of esp_reset_reason_t on the ESP32. */
    inline String resetReason() {
#if defined(ESP32)
        return String(static_cast<int>(esp_reset_reason()));
#else
        return ESP.getResetReason();
#endif
    }

    inline uint32_t maxFreeBlock() {
#if defined(ESP32)
        return ESP.getMaxAllocHeap();
#else
        return ESP.getMaxFreeBlockSize();
#endif
    }

    /** Returns the part of the free heap that is outside the largest block, in percent. */
    inline uint8_t heapFragmentation() {
#if defined(ESP32)
        return 100 - 100ULL * ESP.getMaxAllocHeap() / ESP.getFreeHeap();
#else
        return ESP.getHeapFragmentation();
#endif
    }

    /** Sets the hostname and turns the power saving of the station off. */
    inline void beginWifi(const char *hostname) {
#if defined(ESP32)
        WiFi.setHostname(hostname);
        WiFi.mode(WIFI_STA);
        WiFi.setSleep(false);
#else
        WiFi.hostname(hostname);
        WiFi.setSleepMode(WIFI_NONE_SLEEP);
#endif
    }

    inline void clearNetworks(WifiMulti &wifiMulti) {
#if defined(ESP32)
        wifiMulti.APlistClean();
#else
        wifiMulti.cleanAPlist();
#endif
    }

    /** Calls the handlers when the station gets an IP address and when it disconnects. */
    inline void onWifiChange(void (*connected)(), void (*disconnected)()) {
#if defined(ESP32)
        WiFi.onEvent([connected](arduino_event_id_t, arduino_event_info_t) { connected(); }, ARDUINO_EVENT_WIFI_STA_GOT_IP);
        WiFi.onEvent([disconnected](arduino_event_id_t, arduino_event_info_t) { disconnected(); }, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
#else
        // A handler stays active as long as its object exists.
        static WiFiEventHandler connectHandler =
            WiFi.onStationModeGotIP([connected](const WiFiEventStationModeGotIP &) { connected(); });
        static WiFiEventHandler disconnectHandler =
            WiFi.onStationModeDisconnected([disconnected](const WiFiEventStationModeDisconnected &) { disconnected(); });
#endif
    }

    /** Background work on each pass of the main loop. */
    inline void loop() {
#if defined(ESP32)
        delay(1); // The mDNS service has its own task. Give it and the other tasks time.
#else
        MDNS.update();
#endif
    }
}
