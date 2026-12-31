/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <cstdint>

// Data line of the LEDs, on position D4 of the D1 mini socket.
#if defined(ESP32)
constexpr uint8_t LED_DATA_PIN = 16; // Lolin S2 Mini
#else
constexpr uint8_t LED_DATA_PIN = 2; // Wemos D1 mini, UART1 TX
#endif
