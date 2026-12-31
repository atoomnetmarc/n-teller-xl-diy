/*
 * Copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "DisplayManager.h"
#include "Colors.h"
#include "SegmentGlyphs.h"

#include <cstdio>
#include <cstring>

const char *const DisplayManager::styleNames[StyleCount] = {
    "space", "rainbow", "patches", "amber", "blue", "orange-red",
    "yellow", "red", "pure-green", "yellow-green", "white"};

namespace {
    enum Style : uint8_t { SpaceState, Rainbow, Patches, FirstLedColor };

    // Colors of the n-teller-fsd single-color styles, converted from RGB565.
    const RgbColor ledColors[] = {
        RgbColor(255, 186, 41), // amber
        RgbColor(0, 97, 180),   // blue
        RgbColor(255, 60, 24),  // orange-red
        RgbColor(255, 255, 57), // yellow
        RgbColor(255, 0, 24),   // red
        RgbColor(0, 255, 49),   // pure-green
        RgbColor(213, 255, 49), // yellow-green
        RgbColor(255, 255, 255) // white
    };

    const RgbColor patchesColors[] = {
        RgbColor(0xE4, 0x03, 0x03), RgbColor(0xFF, 0x8C, 0x00), RgbColor(0xFF, 0xED, 0x00),
        RgbColor(0x00, 0x80, 0x26), RgbColor(0x00, 0x4C, 0xFF), RgbColor(0x73, 0x29, 0x82)};

    // Segment centers inside a digit as {x, y}, 0..1 from top left. Same index as segmentPixels.
    const float segmentCenters[8][2] = {
        {1.0f, 1.0f},  // dp
        {0.5f, 0.0f},  // a
        {1.0f, 0.25f}, // b
        {1.0f, 0.75f}, // c
        {0.5f, 1.0f},  // d
        {0.0f, 0.75f}, // e
        {0.0f, 0.25f}, // f
        {0.5f, 0.5f}   // g
    };

    // Frame power budget: all LEDs yellow at the configured luminance.
    // At the default luminance of 44% this is the proven load on a 0.5A supply.
    constexpr uint32_t ChannelSumPerPixel = 128 + 255;

    // Luminance 100% drives the LEDs at 67%: about 750mA with "8888" lit.
    // That needs the 1A supply from the README.
    constexpr uint32_t MaxLuminancePercent = 67;
}

/**
 * Constructs a DisplayManager instance for the LED strip.
 * Initializes the NeoPixel strip.
 */
DisplayManager::DisplayManager(uint8_t dataPin)
    : strip(PixelCount, dataPin) {
}

/**
 * Initializes the LED strip display.
 * Starts the NeoPixel strip and makes all LEDs blue.
 */
void DisplayManager::initialize() {
    strip.Begin();
    all(COLOR_BLUE);
}

/**
 * Displays a number on the 7-segment LED display in the active style.
 * The decimal point of the last digit marks a closed space.
 * Out-of-range values show " -- " or " HH ".
 */
void DisplayManager::displayNumber(int16_t n, bool open) {
    char text[8] = {};
    if (n < 0) {
        std::strcpy(text, " -- ");
    } else if (n > 9999) {
        std::strcpy(text, " HH ");
    } else if (n > 999) {
        snprintf(text, sizeof(text), "%4d", n);
    } else if (n > 99) {
        snprintf(text, sizeof(text), "n%3d", n);
    } else {
        snprintf(text, sizeof(text), "n=%2d", n);
    }
    mOpen = open;
    showStyledText(text, n >= 0 && n <= 9999 && !open);
}

/**
 * Displays text in the active style, with the space state of the last number.
 */
void DisplayManager::showText(const char *text) {
    showStyledText(text, false);
}

/**
 * Displays text in the active style. decimalPoint lights the dp of the last digit.
 */
void DisplayManager::showStyledText(const char *text, bool decimalPoint) {
    const std::lock_guard<platform::Mutex> lock(mMutex);
    setContent(text);
    for (uint8_t digit = 0; digit < 4; ++digit) {
        uint8_t pattern = getPattern(mContent[digit]);
        if (decimalPoint && digit == 3) {
            pattern |= 1 << 7; // bit 7 for dp
        }
        showPattern(digit, pattern, [&](uint8_t segment) {
            return styleColor(digit, segment, mContent[digit], mOpen);
        });
    }
    show();
}

/**
 * Writes a 7-segment pattern for a specific digit position into the frame.
 * color(segment) gives the color of each segment. Unlit segments are black.
 */
template <typename ColorFn>
void DisplayManager::showPattern(uint8_t digit, uint8_t pattern, ColorFn color) {
    const uint16_t base = (3 - digit) * 15; // LSD digit3 at 0-14, MSD digit0 at 45-59

    // Bit order is g, f, e, d, c, b, a, dp; segmentPixels is indexed as 7 - bit.
    for (uint8_t bit = 0; bit < 8; ++bit) {
        const uint8_t segment = 7 - bit;
        const RgbColor segmentColor = color(segment);
        setSegmentColor(digit, bit, segmentColor);
        for (uint16_t offset : segmentPixels[segment]) {
            if (offset != 0xFFFF) { // 0xFFFF marks a missing second LED, as in dp
                mPixels[base + offset] = (pattern & (1 << bit)) ? segmentColor : RgbColor(0);
            }
        }
    }
}

/**
 * Returns the color of one segment in the active style.
 */
RgbColor DisplayManager::styleColor(uint8_t digit, uint8_t segment, char glyph, bool open) const {
    switch (mStyle) {
        case SpaceState:
            if (glyph >= '0' && glyph <= '9') {
                return open ? COLOR_GREEN : COLOR_RED;
            }
            return COLOR_YELLOW;
        case Rainbow: {
            const float x = (digit + segmentCenters[segment][0]) / 4.0f;
            return RgbColor(HsbColor(x * 0.82f + segmentCenters[segment][1] * 0.18f, 1.0f, 1.0f));
        }
        case Patches:
            return patchesColors[segment % 6];
        default:
            return ledColors[mStyle - FirstLedColor];
    }
}

/**
 * Sends the frame to the LED strip.
 * Lowers the luminance when the frame draws more power than the budget.
 */
void DisplayManager::show() {
    uint32_t channelSum = 0;
    for (const RgbColor &pixel : mPixels) {
        channelSum += pixel.R + pixel.G + pixel.B;
    }
    const uint32_t budget = PixelCount * ChannelSumPerPixel;
    const uint32_t luminance = (mLuminance * 255 * MaxLuminancePercent + 5000) / 10000;
    strip.SetLuminance(channelSum > budget ? luminance * budget / channelSum : luminance);
    for (uint16_t i = 0; i < PixelCount; ++i) {
        strip.SetPixelColor(i, mPixels[i]);
    }
    strip.Show();
}

/**
 * Returns the 7-segment pattern of an ASCII character.
 * An unknown character gives 0 (blank).
 */
uint8_t DisplayManager::getPattern(char character) {
    const int index = static_cast<int>(character) - SEGMENT_GLYPH_FIRST_ASCII;
    if (index < 0 || index >= SEGMENT_GLYPH_COUNT) {
        return 0;
    }
    return segment_glyphs[index];
}

/**
 * Displays text on the 4-digit LED display using the specified color.
 * Blanks unused digits.
 */
void DisplayManager::showText(const char *text, RgbColor color) {
    const std::lock_guard<platform::Mutex> lock(mMutex);
    setContent(text);
    for (uint8_t digit = 0; digit < 4; ++digit) {
        showPattern(digit, getPattern(mContent[digit]), [color](uint8_t) { return color; });
    }
    show();
}

const char *DisplayManager::content() const {
    return mContent;
}

/**
 * Returns the colors of all segments as "#RRGGBB" values, separated by commas.
 * The order is digit 0 to 3, each in glyph bit order.
 */
const char *DisplayManager::colors() const {
    return mColorText;
}

uint8_t DisplayManager::style() const {
    return mStyle;
}

void DisplayManager::setStyle(uint8_t style) {
    if (style < StyleCount) {
        mStyle = style;
    }
}

uint8_t DisplayManager::luminance() const {
    return mLuminance;
}

void DisplayManager::setLuminance(uint8_t percent) {
    const std::lock_guard<platform::Mutex> lock(mMutex);
    if (percent >= 1 && percent <= 100) {
        mLuminance = percent;
        show();
    }
}

void DisplayManager::setSegmentColor(uint8_t digit, uint8_t bit, RgbColor color) {
    const size_t index = digit * 8 + bit;
    std::snprintf(mColorText + index * 8, 8, "#%02X%02X%02X", color.R, color.G, color.B);
    mColorText[index * 8 + 7] = index == 4 * 8 - 1 ? '\0' : ',';
}

void DisplayManager::setContent(const char *text) {
    std::strncpy(mContent, text, 4);
}

/**
 * Sets all LEDs to the specified color.
 */
void DisplayManager::all(RgbColor color) {
    const std::lock_guard<platform::Mutex> lock(mMutex);
    for (uint8_t digit = 0; digit < 4; ++digit) {
        for (uint8_t bit = 0; bit < 8; ++bit) {
            setSegmentColor(digit, bit, color);
        }
    }
    for (RgbColor &pixel : mPixels) {
        pixel = color;
    }
    show();
}

/**
 * Pixel offsets per segment. Index 0 is dp, 1 is a, ... 7 is g.
 * Glyph bit order is g, f, e, d, c, b, a, dp, so the index is 7 - bit.
 */
const uint16_t DisplayManager::segmentPixels[8][2] = {
    {2, 0xFFFF}, // dp: pixel 2 (single)
    {11, 12},    // a: pixels 11-12
    {9, 10},     // b: 9-10
    {0, 1},      // c: 0-1
    {3, 4},      // d: 3-4
    {5, 6},      // e: 5-6
    {13, 14},    // f: 13-14
    {7, 8}       // g: 7-8
};
