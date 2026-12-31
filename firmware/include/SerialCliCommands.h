/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <SerialCli.h>

#include <cstdint>

bool startConfigPortal();
void stopConfigPortal();
bool isConfigPortalActive();
void applyMqttConfig();
bool setDisplayStyle(uint8_t style);
bool setDisplayLuminance(uint8_t percent);
void setMqttEnabled(bool enabled);
void reloadWifiNetworks();
void registerSerialCliCommands(cli::SerialCli &cli);
