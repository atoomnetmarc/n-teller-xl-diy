/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "AppConfig.h"

#include <ESP8266WiFi.h>

#include <cstdio>
#include <cstring>

namespace {
    void copyString(char *out, size_t outSize, const char *value) {
        if (outSize == 0) {
            return;
        }
        if (value == nullptr) {
            out[0] = '\0';
            return;
        }
        std::strncpy(out, value, outSize - 1);
        out[outSize - 1] = '\0';
    }
}

AppConfig appConfig;

AppConfig::AppConfig()
    : mStore(mStorage) {
}

const char *AppConfig::AppExtension::name() const {
    return "ntellerxl";
}

bool AppConfig::AppExtension::load(config::Storage &storage) {
    char buffer[128];
    if (storage.getString("mqtt_broker", buffer, sizeof(buffer))) {
        copyString(broker, sizeof(broker), buffer);
    }
    if (storage.getString("mqtt_checked_in_topic", buffer, sizeof(buffer))) {
        copyString(checkedInTopic, sizeof(checkedInTopic), buffer);
    }
    if (storage.getString("mqtt_state_topic", buffer, sizeof(buffer))) {
        copyString(stateTopic, sizeof(stateTopic), buffer);
    }
    port = static_cast<uint16_t>(storage.getInt("mqtt_port", port));
    displayStyle = static_cast<uint8_t>(storage.getInt("display_style", displayStyle));
    displayLuminance = static_cast<uint8_t>(storage.getInt("display_luminance", displayLuminance));
    return true;
}

bool AppConfig::AppExtension::save(config::Storage &storage) const {
    bool ok = storage.putString("mqtt_broker", broker);
    ok = storage.putString("mqtt_checked_in_topic", checkedInTopic) && ok;
    ok = storage.putString("mqtt_state_topic", stateTopic) && ok;
    ok = storage.putInt("mqtt_port", port) && ok;
    ok = storage.putInt("display_style", displayStyle) && ok;
    ok = storage.putInt("display_luminance", displayLuminance) && ok;
    return ok;
}

void AppConfig::AppExtension::clear() {
    copyString(broker, sizeof(broker), "revspace.nl");
    copyString(checkedInTopic, sizeof(checkedInTopic), "revspace/doorduino/checked-in");
    copyString(stateTopic, sizeof(stateTopic), "revspace/state");
    port = 1883;
    displayStyle = 0;
    displayLuminance = 44;
}

bool AppConfig::begin() {
    String mac = WiFi.macAddress();
    mac.replace(":", "");
    mac.toLowerCase();
    const char *suffix = mac.length() >= 6 ? mac.c_str() + mac.length() - 6 : mac.c_str();
    char defaultHostname[33];
    std::snprintf(defaultHostname, sizeof(defaultHostname), "ntellerxl-%s", suffix);

    if (!mStorage.begin()) {
        return false;
    }

    if (!mStore.begin(&mExtension)) {
        return false;
    }

    mStore.setDefaultHostname(defaultHostname);
    const char *stored = mStore.hostname();
    if (std::strncmp(stored, "nteller-", 8) == 0 && std::strlen(stored) == 20) {
        mStore.setHostname("");
    }

    if (mStore.wifiNetworkCount() == 0 || mStore.wifiNetwork(0).ssid[0] == '\0') {
        const String ssid = WiFi.SSID();
        const String password = WiFi.psk();
        if (ssid.length() > 0) {
            saveWifi(ssid.c_str(), password.c_str());
        }
    }

    return true;
}

const char *AppConfig::hostname() const {
    return mStore.hostname();
}

const char *AppConfig::mqttBroker() const {
    return mExtension.broker;
}

uint16_t AppConfig::mqttPort() const {
    return mExtension.port;
}

const char *AppConfig::checkedInTopic() const {
    return mExtension.checkedInTopic;
}

const char *AppConfig::stateTopic() const {
    return mExtension.stateTopic;
}

uint8_t AppConfig::displayStyle() const {
    return mExtension.displayStyle;
}

uint8_t AppConfig::displayLuminance() const {
    return mExtension.displayLuminance;
}

size_t AppConfig::wifiNetworkCount() const {
    return mStore.wifiNetworkCount();
}

const config::WifiNetwork &AppConfig::wifiNetwork(size_t index) const {
    return mStore.wifiNetwork(index);
}

bool AppConfig::saveWifi(const char *ssid, const char *password) {
    config::WifiNetwork network{};
    copyString(network.ssid, sizeof(network.ssid), ssid);
    copyString(network.pass, sizeof(network.pass), password);
    return mStore.setWifiNetworks(&network, 1);
}

bool AppConfig::setMqttBroker(const char *value) {
    copyString(mExtension.broker, sizeof(mExtension.broker), value);
    return mExtension.save(mStorage);
}

bool AppConfig::setMqttPort(uint16_t value) {
    mExtension.port = value;
    return mExtension.save(mStorage);
}

bool AppConfig::setCheckedInTopic(const char *value) {
    copyString(mExtension.checkedInTopic, sizeof(mExtension.checkedInTopic), value);
    return mExtension.save(mStorage);
}

bool AppConfig::setStateTopic(const char *value) {
    copyString(mExtension.stateTopic, sizeof(mExtension.stateTopic), value);
    return mExtension.save(mStorage);
}

bool AppConfig::setMqtt(const char *broker, uint16_t port, const char *checkedInTopic, const char *stateTopic) {
    copyString(mExtension.broker, sizeof(mExtension.broker), broker);
    mExtension.port = port;
    copyString(mExtension.checkedInTopic, sizeof(mExtension.checkedInTopic), checkedInTopic);
    copyString(mExtension.stateTopic, sizeof(mExtension.stateTopic), stateTopic);
    return mExtension.save(mStorage);
}

bool AppConfig::setDisplayStyle(uint8_t value) {
    mExtension.displayStyle = value;
    return mExtension.save(mStorage);
}

bool AppConfig::setDisplayLuminance(uint8_t value) {
    mExtension.displayLuminance = value;
    return mExtension.save(mStorage);
}

config::ConfigStore &AppConfig::store() {
    return mStore;
}
