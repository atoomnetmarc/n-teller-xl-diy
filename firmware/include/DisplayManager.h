/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DISPLAY_MANAGER_H
#define DISPLAY_MANAGER_H

#include "Colors.h"
#include "Platform.h"

class DisplayManager {
public:
    static constexpr uint8_t StyleCount = 11;
    static const char *const styleNames[StyleCount];

    DisplayManager(uint8_t dataPin);
    void initialize();
    void displayNumber(int16_t n, bool open = true);
    uint8_t getPattern(char character);
    void showText(const char *text);
    void showText(const char *text, RgbColor color);
    const char *content() const;
    const char *colors() const;
    uint8_t style() const;
    void setStyle(uint8_t style);
    uint8_t luminance() const;
    void setLuminance(uint8_t percent);
    void all(RgbColor color);

private:
    static constexpr uint16_t PixelCount = 60;
    NeoPixelBusLg<NeoGrbFeature, platform::LedMethod, NeoGammaNullMethod> strip;
    platform::Mutex mMutex;
    RgbColor mPixels[PixelCount];
    uint8_t mStyle = 0;
    bool mOpen = true;
    uint8_t mLuminance = 44; // percent
    char mContent[5] = {};
    char mColorText[4 * 8 * 8] = {};

    template <typename ColorFn>
    void showPattern(uint8_t digit, uint8_t pattern, ColorFn color);
    void showStyledText(const char *text, bool decimalPoint);
    RgbColor styleColor(uint8_t digit, uint8_t segment, char glyph, bool open) const;
    void show();
    void setContent(const char *text);
    void setSegmentColor(uint8_t digit, uint8_t bit, RgbColor color);

    static const uint16_t segmentPixels[8][2];
};

#endif
