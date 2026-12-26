/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <Arduino.h>

#include <ESP8266WiFi.h>
#include <ESP8266WiFiMulti.h>
#include <ESP8266mDNS.h>
#include <Ticker.h>

#include "AppConfig.h"
#include "Colors.h"
#include "DisplayManager.h"
#include "SerialCliCommands.h"
#include <AsyncMqttClient.h>
#include <DevicePortal.h>
#include <PortalJson.h>
#include <WebContent.h>

#include <cstdio>
#include <cstring>
#include <memory>

#define ESP8266_DRD_USE_RTC       true
#define DOUBLERESETDETECTOR_DEBUG true
#define DRD_TIMEOUT               2
#define DRD_ADDRESS               0
#include <ESP_DoubleResetDetector.h>
DoubleResetDetector *drd;

static cli::SerialCli serialCli([](const char *data, size_t len) {
    Serial.write(data, len);
},
                                "n-teller-xl-diy - Serial Commands");

DisplayManager display(4);

String name;

AsyncMqttClient mqttClient;
Ticker mqttReconnectTimer;

WiFiEventHandler wifiConnectHandler;
WiFiEventHandler wifiDisconnectHandler;

ESP8266WiFiMulti wifiMulti;
static const uint32_t WIFI_RETRY_MS = 10000;
static uint32_t lastWifiAttemptMs = 0;

static bool mqttEnabled = true;

/**
 * Starts the connection to the MQTT server.
 */
void connectToMqtt() {
    if (!mqttEnabled) {
        return;
    }
    Serial.println("Connecting to MQTT server");
    mqttClient.connect();
}

static int16_t checkedin = 0;
static uint8_t state = 0;
static std::unique_ptr<portal::DevicePortal> devicePortal;

namespace {
    portal::PortalConfig portalConfig() {
        portal::PortalConfig cfg;
        cfg.cookieName = "ntellerxl_session";
        cfg.apPrefix = "ntellerxl-";
        cfg.appCss = WEBUI_APP_CSS;
        cfg.appCssLen = WEBUI_APP_CSS_LEN;
        cfg.appJs = WEBUI_APP_JS;
        cfg.appJsLen = WEBUI_APP_JS_LEN;
        return cfg;
    }
}

namespace {
    bool sendIfLocked(AsyncWebServerRequest *request) {
        if (devicePortal->isUnlocked(request)) {
            return false;
        }
        request->send(401, "application/json", "{\"ok\":false,\"error\":\"locked\"}");
        return true;
    }

    void sendSettings(AsyncWebServerRequest *request) {
        char broker[132];
        char checkedInTopic[132];
        char stateTopic[132];
        if (!portal::escapeJson(appConfig.mqttBroker(), broker, sizeof(broker)) ||
            !portal::escapeJson(appConfig.checkedInTopic(), checkedInTopic, sizeof(checkedInTopic)) ||
            !portal::escapeJson(appConfig.stateTopic(), stateTopic, sizeof(stateTopic))) {
            request->send(500, "application/json", "{\"ok\":false,\"error\":\"encoding failed\"}");
            return;
        }
        char json[512];
        std::snprintf(json, sizeof(json),
                      "{\"mqttBroker\":%s,\"mqttPort\":%u,\"mqttCheckedInTopic\":%s,\"mqttStateTopic\":%s}",
                      broker, appConfig.mqttPort(), checkedInTopic, stateTopic);
        request->send(200, "application/json", json);
    }

    void saveSettings(AsyncWebServerRequest *request) {
        if (sendIfLocked(request)) {
            return;
        }
        const String broker = request->arg("mqttBroker");
        const long port = request->arg("mqttPort").toInt();
        const String checkedInTopic = request->arg("mqttCheckedInTopic");
        const String stateTopic = request->arg("mqttStateTopic");
        if (broker.isEmpty() || port <= 0 || port > 65535 || checkedInTopic.isEmpty() || stateTopic.isEmpty()) {
            request->send(400, "application/json", "{\"ok\":false,\"error\":\"invalid settings\"}");
            return;
        }
        if (!appConfig.setMqtt(broker.c_str(), static_cast<uint16_t>(port), checkedInTopic.c_str(), stateTopic.c_str())) {
            request->send(500, "application/json", "{\"ok\":false,\"error\":\"save failed\"}");
            return;
        }
        applyMqttConfig();
        request->send(200, "application/json", "{\"ok\":true}");
    }

    // Applies one optional display argument and returns the HTTP status.
    int applyDisplayArg(AsyncWebServerRequest *request, const char *name, long min, long max, bool (*apply)(uint8_t)) {
        if (!request->hasArg(name)) {
            return 200;
        }
        const long value = request->arg(name).toInt();
        if (value < min || value > max) {
            return 400;
        }
        return apply(static_cast<uint8_t>(value)) ? 200 : 500;
    }

    void saveDisplay(AsyncWebServerRequest *request) {
        if (sendIfLocked(request)) {
            return;
        }
        int status = applyDisplayArg(request, "style", 0, DisplayManager::StyleCount - 1, setDisplayStyle);
        if (status == 200) {
            status = applyDisplayArg(request, "luminance", 1, 100, setDisplayLuminance);
        }
        request->send(status, "application/json",
                      status == 200   ? "{\"ok\":true}"
                      : status == 400 ? "{\"ok\":false,\"error\":\"invalid value\"}"
                                      : "{\"ok\":false,\"error\":\"save failed\"}");
    }
}

void applyMqttConfig() {
    mqttClient.setServer(appConfig.mqttBroker(), appConfig.mqttPort());
    // onMqttDisconnect reconnects with the new settings.
    mqttClient.disconnect();
}

bool setDisplayStyle(uint8_t style) {
    display.setStyle(style);
    if (!isConfigPortalActive()) {
        display.displayNumber(checkedin, state);
    }
    return appConfig.setDisplayStyle(style);
}

bool setDisplayLuminance(uint8_t percent) {
    display.setLuminance(percent);
    return appConfig.setDisplayLuminance(percent);
}

void setMqttEnabled(bool enabled) {
    mqttEnabled = enabled;
    mqttReconnectTimer.detach();
    if (enabled) {
        connectToMqtt();
    } else {
        mqttClient.disconnect();
    }
}

void reloadWifiNetworks() {
    wifiMulti.cleanAPlist();
    for (size_t i = 0; i < appConfig.wifiNetworkCount(); ++i) {
        const config::WifiNetwork &network = appConfig.wifiNetwork(i);
        wifiMulti.addAP(network.ssid, network.pass);
    }
    // The loop connects to the strongest stored network.
    WiFi.disconnect();
}

bool isConfigPortalActive() {
    return devicePortal != nullptr && devicePortal->isApActive();
}

bool startConfigPortal() {
    return devicePortal != nullptr && devicePortal->startConfigAp();
}

void stopConfigPortal() {
    if (devicePortal != nullptr) {
        devicePortal->stopConfigAp();
    }
}

/**
 * Handles the WiFi connection event.
 * Displays "viFi" on the LED strip and starts the MQTT connection.
 */
void onWifiConnect(const WiFiEventStationModeGotIP &event) {
    if (!isConfigPortalActive()) {
        display.showText("viFi", COLOR_YELLOW);
    }
    Serial.println("WiFi connected.");
    connectToMqtt();
}

/**
 * Handles the WiFi disconnection event.
 * Logs the disconnection and stops the MQTT reconnect timer.
 */
void onWifiDisconnect(const WiFiEventStationModeDisconnected &event) {
    Serial.println("WiFi has disconnected.");
    mqttReconnectTimer.detach();
}

/**
 * Handles the MQTT subscription acknowledgment.
 * Logs the successful subscription.
 */
void onMqttSubscribe(uint16_t packetId, uint8_t qos) {
    Serial.println("Subscription to topic acknowledged.");
}

/**
 * Handles the MQTT connection event.
 * Displays "MQtt" on the LED strip, logs the connection, and subscribes to the topics.
 */
void onMqttConnect(bool sessionPresent) {
    if (!isConfigPortalActive()) {
        display.showText("MQtt", COLOR_YELLOW);
    }
    Serial.println("Connected to MQTT server.");
    Serial.println("Subscribing topics.");
    mqttClient.subscribe(appConfig.checkedInTopic(), 0);
    mqttClient.subscribe(appConfig.stateTopic(), 0);
}

/**
 * Handles the MQTT disconnection event.
 * Logs the disconnection and schedules a reconnect if WiFi is connected.
 */
void onMqttDisconnect(AsyncMqttClientDisconnectReason reason) {
    Serial.println("I seem to be disconnected from the MQTT server.");
    if (WiFi.isConnected()) {
        Serial.println("Lets reconnect to MQTT server.");
        mqttReconnectTimer.once(2, connectToMqtt);
    }
}

/**
 * Handles incoming MQTT messages.
 * Reads the checked-in count and the state from their topics and updates the display.
 */
void onMqttMessage(char *topic, char *payload, AsyncMqttClientMessageProperties properties, size_t len, size_t index, size_t total) {
    String topicString = topic;

    Serial.print("A MQTT message has arrived on topic: ");
    Serial.println(topicString);

    // Ignore payloads that are longer than expected.
    if (len > 32) {
        Serial.println("Ignoring payload.");
        return;
    }

    Serial.print("MQTT payload: ");

    char payloadChars[len + 1];
    for (uint8_t i = 0; i < len; i++) {
        payloadChars[i] = payload[i];
    }
    payloadChars[len] = '\0';

    String payloadString = payloadChars;

    Serial.println(payloadString);

    if (topicString == appConfig.checkedInTopic()) {
        checkedin = payloadString.toInt();
    }

    if (topicString == appConfig.stateTopic()) {
        state = (payloadString == "open");
    }

    if (!isConfigPortalActive()) {
        display.displayNumber(checkedin, state);
    }
}

/**
 * Arduino setup function.
 * Initializes serial, display, WiFi, MQTT, mDNS, and the web server.
 * Starts the config AP after a double reset.
 */
void setup() {
    drd = new DoubleResetDetector(DRD_TIMEOUT, DRD_ADDRESS);

    Serial.begin(115200);

    Serial.println("setup() starting.");

    if (!appConfig.begin()) {
        Serial.println("ConfigStore initialization failed.");
    }
    registerSerialCliCommands(serialCli);
    name = appConfig.hostname();

    Serial.print("Hello there! My hostname is ");
    Serial.println(name);

    Serial.println("Configuring LED strip.");
    display.setStyle(appConfig.displayStyle());
    display.initialize();
    display.setLuminance(appConfig.displayLuminance());

    Serial.println("Starting WiFi.");
    WiFi.hostname(name.c_str());
    WiFi.setSleepMode(WIFI_NONE_SLEEP);

    devicePortal.reset(new portal::DevicePortal(appConfig.store(), portalConfig()));
    devicePortal->setPasswordVerifier([](const char *password, const char *hash) {
        return std::strcmp(password, hash) == 0;
    });
    devicePortal->setPasswordWriter([](const char *password) {
        return appConfig.store().setPasswordHash(password);
    });
    devicePortal->setStatusProvider([](char *out, size_t outSize) {
        std::snprintf(out, outSize,
                      "\"checkedIn\":%d,\"spaceState\":\"%s\",\"display\":\"%s\",\"displayColors\":\"%s\","
                      "\"displayStyle\":%u,\"displayLuminance\":%u,"
                      "\"mqttConnected\":%s",
                      checkedin, state == 1 ? "open" : "closed", display.content(), display.colors(),
                      display.style(), display.luminance(), mqttClient.connected() ? "true" : "false");
    });
    devicePortal->setDeviceInfoProvider([](char *out, size_t outSize) {
        std::snprintf(out, outSize,
                      "\"chipId\":\"%06X\",\"core\":\"%s\",\"sdk\":\"%s\",\"flash\":%u,\"reset\":\"%s\"",
                      ESP.getChipId(), ESP.getCoreVersion().c_str(), ESP.getSdkVersion(),
                      ESP.getFlashChipRealSize(), ESP.getResetReason().c_str());
    });
    devicePortal->setExtraRouteRegistrar([](AsyncWebServer &server) {
        server.on("/api/settings", HTTP_GET, sendSettings);
        server.on("/api/settings", HTTP_POST, saveSettings);
        server.on("/api/display", HTTP_POST, saveDisplay);
    });
    devicePortal->setApStateCallback([](bool active) {
        if (active) {
            display.showText("_AP_", COLOR_YELLOW);
        } else {
            display.displayNumber(checkedin, state);
        }
    });
    devicePortal->setCredentialsChangedCallback(reloadWifiNetworks);
    devicePortal->begin();

    reloadWifiNetworks();

    if (drd->detectDoubleReset()) {
        Serial.println("Double reset detected. Starting config AP.");
        devicePortal->startConfigAp();
    } else {

        // All LEDs are blue now
        delay(2500);

        // All LEDs green
        display.all(COLOR_GREEN);
        delay(2500);

        // All LEDs red
        display.all(COLOR_RED);
        delay(2500);

        // All LEDs yellow
        display.all(COLOR_YELLOW);

        display.showText("Conn", COLOR_YELLOW);

        if (appConfig.wifiNetworkCount() == 0) {
            devicePortal->startConfigAp();
        }
    }

    wifiConnectHandler = WiFi.onStationModeGotIP(onWifiConnect);
    wifiDisconnectHandler = WiFi.onStationModeDisconnected(onWifiDisconnect);

    mqttClient.onConnect(onMqttConnect);
    mqttClient.onDisconnect(onMqttDisconnect);
    mqttClient.onSubscribe(onMqttSubscribe);
    mqttClient.onMessage(onMqttMessage);
    mqttClient.setClientId(name.c_str());
    mqttClient.setServer(appConfig.mqttBroker(), appConfig.mqttPort());

    if (!MDNS.begin(name.c_str())) {
        Serial.println("Error starting mDNS.");
    } else {
        Serial.println("mDNS started.");
        MDNS.addService("http", "tcp", 80);
    }

    Serial.println("setup() done.");
}

/**
 * Arduino loop function.
 * Handles serial commands, WiFi reconnects, the web server, mDNS, and the double reset detector on each pass.
 */
void loop() {
    while (Serial.available()) {
        serialCli.feed(static_cast<char>(Serial.read()));
    }
    if (!isConfigPortalActive() && appConfig.wifiNetworkCount() > 0 && !WiFi.isConnected() &&
        (lastWifiAttemptMs == 0 || millis() - lastWifiAttemptMs >= WIFI_RETRY_MS)) {
        lastWifiAttemptMs = millis();
        wifiMulti.run();
    }
    devicePortal->loop();
    MDNS.update();
    drd->loop();
}