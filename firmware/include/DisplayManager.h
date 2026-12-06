/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include "Colors.h"
#include <NeoPixelBusLg.h>

class DisplayManager {
public:
    DisplayManager(uint8_t dataPin);
    void initialize();
    void displayNumber(int16_t n, bool open = true);
    void showPattern(uint8_t digit, uint8_t pattern, RgbColor color);
    uint8_t getPattern(char character);
    void showText(const char *text, RgbColor color);
    const char *content() const;
    static uint8_t brightness;
    void all(RgbColor color);
    NeoPixelBusLg<NeoGrbFeature, NeoEsp8266Uart1Sk6812Method, NeoGammaNullMethod> strip;

private:
    static constexpr uint16_t PixelCount = 60;
    char mContent[5] = {};

    void setContent(const char *text);

    static const uint8_t PATTERN_UNDEFINED = 0b11001001;
    static const uint8_t patterns[96];
    static const uint16_t segmentPixels[8][2];
};

#endif