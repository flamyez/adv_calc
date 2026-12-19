#pragma once

#include <cmath>
#include <cstdio>
#include "Graph.h"
#include "Screen.h"

namespace GraphScreen {
constexpr int left = 42, top = 42, width = 188, height = 60;
constexpr int right = left + width - 1, bottom = top + height - 1;

inline uint16_t blend(uint16_t foreground, uint16_t background) {
    // Average the RGB565 components independently to avoid cross-channel carry.
    return ((foreground & 0xF7DE) >> 1) + ((background & 0xF7DE) >> 1);
}

inline double gridStep(double span, double targetIntervals) {
    const double requested = span / targetIntervals;
    const double magnitude = std::pow(10.0, std::floor(std::log10(requested)));
    const double ratio = requested / magnitude;
    const double multiple = ratio <= 1 ? 1 : ratio <= 2 ? 2 : ratio <= 5 ? 5 : 10;
    return multiple * magnitude;
}

inline void drawGrid(M5Canvas& canvas, const CalcScreen::Palette& palette,
                     double lower, double upper, bool vertical) {
    const int pixels = vertical ? width : height;
    const double span = upper - lower;
    const double step = gridStep(span, vertical ? 11 : 4);
    if (!(step > 0) || !std::isfinite(step)) return;
    const double first = std::ceil(lower / step) * step;
    const uint16_t gridColor = blend(palette.line, palette.paper);
    for (int tick = 0; tick <= 12; ++tick) {
        const double value = first + tick * step;
        const int pixel = std::lround((value - lower) / span * (pixels - 1));
        if (pixel < 0 || pixel >= pixels) break;
        if (vertical) {
            for (int y = top; y <= bottom; y += 2)
                canvas.drawPixel(left + pixel, y, gridColor);
        } else {
            for (int x = left; x <= right; x += 2)
                canvas.drawPixel(x, bottom - pixel, gridColor);
        }
    }
    if (lower <= 0 && upper >= 0) {
        const int axis = std::lround(-lower / span * (pixels - 1));
        if (vertical) canvas.drawFastVLine(left + axis, top, height, palette.line);
        else canvas.drawFastHLine(left, bottom - axis, width, palette.line);
    }
}

inline void drawValue(M5Canvas& canvas, double value, int x, int y, int maxWidth) {
    char label[16];
    for (int digits = 4; digits >= 1; --digits) {
        std::snprintf(label, sizeof(label), "%.*g", digits, value == 0 ? 0.0 : value);
        if (canvas.textWidth(label) <= maxWidth) {
            canvas.drawString(label, x, y);
            return;
        }
    }
}

inline void drawFormula(M5Canvas& canvas, const CalcScreen::Palette& palette,
                        const String& input, int cursor, bool blink, bool invalid,
                        CalcScreen::Motion& caretMotion, int& previousFirst, uint32_t now,
                        int insertedStart, int insertedEnd, int glyphOffset) {
    constexpr int textX = 35;
    const int textWidth = invalid ? 158 : 192;
    const int length = input.length();
    cursor = constrain(cursor, 0, length);
    int first = 0;
    int last = min(length, cursor + 1);
    canvas.setFont(&Plex::Medium11);
    canvas.setTextDatum(ML_DATUM);
    canvas.setTextColor(palette.accent);
    canvas.drawString("y =", 10, 30);
    while (first < cursor && canvas.textWidth(input.substring(first, last)) > textWidth)
        ++first;
    while (last < length && canvas.textWidth(input.substring(first, last + 1)) <= textWidth)
        ++last;

    canvas.setClipRect(textX, 22, textWidth + 2, 17);
    const int animatedFirst = max(first, insertedStart);
    const int animatedLast = min(last, insertedEnd);
    if (glyphOffset && animatedFirst < animatedLast) {
        canvas.drawString(input.substring(first, animatedFirst), textX, 30);
        canvas.drawString(input.substring(animatedFirst, animatedLast),
                          textX + canvas.textWidth(input.substring(first, animatedFirst)), 30 + glyphOffset);
        canvas.drawString(input.substring(animatedLast, last),
                          textX + canvas.textWidth(input.substring(first, animatedLast)), 30);
    } else {
        canvas.drawString(input.substring(first, last), textX, 30);
    }
    const int caret = textX + canvas.textWidth(input.substring(first, cursor));
    if (previousFirst != first) caretMotion.snap(caret);
    else caretMotion.move(caret, now);
    previousFirst = first;
    if (blink) {
        canvas.drawFastVLine(caretMotion.value(now), 24, 13, palette.accent);
    }
    canvas.clearClipRect();

    canvas.setFont(&Plex::Regular10);
    canvas.setTextColor(palette.muted);
    if (first > 0) canvas.drawString("<", 28, 30);
    if (last < length) canvas.drawString(">", textX + textWidth + 2, 30);
    if (invalid) {
        canvas.setTextDatum(MR_DATUM);
        canvas.setTextColor(palette.warning);
        canvas.drawString("error", 230, 30);
    }
}
} // namespace GraphScreen

inline void drawGraph(M5Canvas& canvas, Graph::State& state, const String& input,
                      int cursor, bool blink, bool dark, bool degrees, int battery,
                      CalcScreen::Motion& caretMotion, int& previousFirst, uint32_t now,
                      int insertedStart, int insertedEnd, int glyphOffset, int revealX) {
    using namespace GraphScreen;
    const auto& palette = CalcScreen::current;
    const bool invalid = state.error >= 0;
    CalcScreen::header(canvas, palette, degrees, battery);
    drawFormula(canvas, palette, input, cursor, blink, invalid, caretMotion, previousFirst,
                now, insertedStart, insertedEnd, glyphOffset);

    const double minX = state.centerX - state.halfX;
    const double maxX = state.centerX + state.halfX;
    const double minY = state.centerY - state.verticalHalfSpan(width, height);
    const double maxY = state.centerY + state.verticalHalfSpan(width, height);
    canvas.drawRect(left, top, width, height, blend(palette.line, palette.paper));
    drawGrid(canvas, palette, minX, maxX, true);
    drawGrid(canvas, palette, minY, maxY, false);

    int count = 0;
    const auto* segments = state.segments(width, height, count);
    const uint16_t curve = invalid ? blend(palette.accent, palette.paper) : palette.accent;
    if (revealX >= 0) {
        canvas.setClipRect(left, top, min(width, revealX + 1), height);
        for (int i = 0; i < count; ++i) {
            const auto& segment = segments[i];
            if (segment.x0 > revealX) break;
            canvas.drawLine(left + segment.x0, top + segment.y0,
                            left + segment.x1, top + segment.y1, curve);
        }
        canvas.clearClipRect();
    }
    const int cx = left + width / 2;
    const int cy = top + height / 2;
    canvas.drawFastHLine(cx - 3, cy, 7, palette.ink);
    canvas.drawFastVLine(cx, cy - 3, 7, palette.ink);

    canvas.setFont(&Plex::Regular10);
    canvas.setTextColor(palette.muted);
    canvas.setTextDatum(TR_DATUM);
    drawValue(canvas, maxY, left - 3, top, left - 6);
    canvas.setTextDatum(BR_DATUM);
    drawValue(canvas, minY, left - 3, bottom + 1, left - 6);
    canvas.setTextDatum(TL_DATUM);
    drawValue(canvas, minX, left, bottom + 2, width / 2);
    canvas.setTextDatum(TR_DATUM);
    drawValue(canvas, maxX, right + 1, bottom + 2, width / 2);
    canvas.setTextDatum(TL_DATUM);
}
