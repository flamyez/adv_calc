#pragma once
#include <M5Cardputer.h>
#include "fonts/Plex.h"

namespace CalcScreen {
constexpr int resultPageChars = 35;
struct Palette {
    uint16_t paper, bar, ink, muted, line, accent, warning;
};

constexpr Palette light = {0xF7BF, 0xEF5E, 0x1083, 0x526D, 0xB5D9, 0x22F0, 0xB102};
constexpr Palette night = {0x0861, 0x1082, 0xFFFF, 0xAD55, 0x4208, 0xFD08, 0xFB8D};

static Palette current = night;
static uint8_t highlightMode = 1;

struct Motion {
    int from, target;
    uint32_t started = 0;
    uint16_t duration;

    Motion(int value, uint16_t duration) : from(value), target(value), duration(duration) {}

    bool active(uint32_t now) const { return from != target && now - started < duration; }

    int value(uint32_t now) const {
        if (!active(now)) return target;
        const int remaining = duration - (now - started);
        return target + (from - target) * remaining * remaining / (duration * duration);
    }

    void move(int next, uint32_t now) {
        if (next == target) return;
        from = value(now);
        target = next;
        started = now;
    }

    void snap(int next) { from = target = next; }
};

inline void footer(M5Canvas& c, const Palette& p, int active, int focus,
                   int outlineX, int outlineWidth) {
    const uint16_t idle = p.paper == light.paper ? 0xAD96 : 0x52AA;
    const uint16_t gear = active == 4 ? p.ink : idle;
    c.setTextDatum(TL_DATUM);
    c.fillRect(0, 115, 240, 20, p.bar);
    c.drawFastHLine(0, 115, 240, p.line);
    c.fillRoundRect(10, 119, 10, 13, 2, active == 0 ? p.ink : idle);
    c.fillRect(12, 121, 6, 3, p.bar);
    for (int x = 12; x <= 18; x += 3)
        for (int y = 126; y <= 130; y += 2) c.drawPixel(x, y, p.bar);
    const uint16_t arrows = active == 1 ? p.ink : idle;
    for (int i = 0; i < 2; ++i) {
        int x = i ? 32 : 44, y = i ? 128 : 122, dx = i ? 3 : -3;
        c.drawFastHLine(32, y, 13, arrows);
        c.drawLine(x, y, x + dx, y - 3, arrows);
        c.drawLine(x, y, x + dx, y + 3, arrows);
    }
    const uint16_t plot = active == 2 ? p.ink : idle;
    c.drawFastVLine(55, 120, 11, plot);
    c.drawFastHLine(55, 130, 13, plot);
    c.drawLine(57, 127, 60, 124, plot);
    c.drawLine(60, 124, 63, 126, plot);
    c.drawLine(63, 126, 67, 121, plot);
    const auto wifi = active == 3 ? p.ink : idle;
    // Three concentric arcs above the shared centre.
    for (int y = 1; y <= 11; ++y) {
        for (int x = -min(y, 7); x <= min(y, 7); ++x) {
            int r2 = x*x + y*y;
            if ((r2 >= 90 && r2 <= 121) || (r2 >= 42 && r2 <= 64) ||
                (r2 >= 12 && r2 <= 25))
                c.drawPixel(84+x, 130-y, wifi);
        }
    }
    c.fillCircle(84, 130, 1, wifi);
    c.fillCircle(107, 125, 5, gear);
    c.fillRect(106, 118, 3, 15, gear);
    c.fillRect(100, 124, 15, 3, gear);
    for (int dx : {-5, 3})
        for (int dy : {-5, 3}) c.fillRect(107+dx,125+dy,3,3,gear);
    c.fillCircle(107, 125, 2, p.bar);
    c.setFont(&Plex::Regular10);
    c.setTextColor(p.ink);
    if (outlineWidth > 0) {
        const int radius = min(4, outlineWidth / 2);
        c.drawRoundRect(outlineX + (21 - outlineWidth) / 2, 116, outlineWidth, 19, radius, p.accent);
    }
    if (focus >= 0) {
        c.setTextColor(p.accent);
        const char* names[] = {"Calculator", "Converter", "Graph", "Wi-Fi", "Settings"};
        c.setTextDatum(TR_DATUM);
        c.drawString(names[focus], 230, 122);
        c.setTextDatum(TL_DATUM);
    } else c.drawString("[Opt] Help", 170, 122);
}
inline void header(M5Canvas& canvas, const Palette& p, bool degrees, int battery) {
    canvas.fillSprite(p.paper);
    canvas.setTextSize(1);
    canvas.setTextDatum(TL_DATUM);
    canvas.fillRect(0, 0, 240, 21, p.bar);
    canvas.drawFastHLine(0, 20, 240, p.line);
    canvas.setFont(&Plex::Medium11);
    canvas.setTextColor(p.ink);
    canvas.drawString("adv_calc", 10, 3);
    canvas.setFont(&Plex::Regular10);
    canvas.setTextColor(p.muted);
    // Keep fixed, disjoint cells for the angle mode, four-character
    // percentage and battery icon, including when the battery reaches 100%.
    canvas.drawString(degrees ? "DEG" : "RAD", 149, 5);
    canvas.drawRoundRect(215, 6, 14, 8, 2, p.muted);
    canvas.fillRect(229, 8, 2, 4, p.muted);
    if (battery >= 0 && battery <= 100) {
        constexpr int percentRight = 208;
        const String percentage = String(battery) + "%";
        canvas.setClipRect(178, 2, 31, 16);
        canvas.drawString(percentage, percentRight - canvas.textWidth(percentage.c_str()), 5);
        canvas.clearClipRect();
        if (battery >= 10) canvas.fillRect(217, 8, battery / 10, 4, p.muted);
    }
}
} // namespace CalcScreen

inline void drawCalculator(M5Canvas& canvas, const String& input, int cursor,
                           bool blink, CalcScreen::Motion& caretMotion, uint32_t now,
                           int insertedStart, int insertedEnd, int glyphOffset,
                           const String& previous, const String& result, int resultPage, int resultOffset,
                           int error, bool dark, bool degrees, int battery) {
    const auto& p = CalcScreen::current;
    CalcScreen::header(canvas, p, degrees, battery);
    canvas.setFont(&Plex::Regular10);
    String history = previous.substring(0, 48);
    if (history.length() < previous.length() || canvas.textWidth(history.c_str()) > 220) {
        while (history.length() && canvas.textWidth(history.c_str()) > 205)
            history.remove(history.length() - 1);
        history += "...";
    }
    canvas.drawString(history, 10, 25);

    canvas.setFont(&Plex::SemiBold19);
    const int length = input.length();
    int offsets[129] = {};
    for (int i = 0; i < length; ++i) {
        int width = canvas.textWidth(String(input[i]).c_str());
        offsets[i+1] = offsets[i] + max(11, width+1) + (strchr("+-=",input[i]) ? 12 : 0);
    }
    int first = 0, last = 0;
    while (offsets[cursor + (cursor < length)] - offsets[first] > 217) ++first;
    while (last < length && offsets[last+1] - offsets[first] <= 217) ++last;
    canvas.setTextDatum(MC_DATUM);
    bool function = false;
    for (int i = 0; i < last; ++i) {
        if (isupper(input[i])) function = true;
        else if (!isalpha(input[i])) function = false;
        if (i < first) continue;
        const int x = 11 + offsets[i] - offsets[first];
        const int step = offsets[i+1] - offsets[i];
        const bool colored = ((CalcScreen::highlightMode & 1) && function) || ((CalcScreen::highlightMode & 2) && strchr("()", input[i]));
        bool marked = error == i || error == -2;
        if (marked) canvas.fillRect(x, 46, step, 22, 0x8000);
        canvas.setTextColor(marked ? 0xFFFF : (colored ? p.accent : p.ink), marked ? 0x8000 : p.paper);
        const int rise = i >= insertedStart && i < insertedEnd ? glyphOffset : 0;
        canvas.drawString(String(input[i]), x + step/2, 57 + rise);
    }
    const int caretX = 10 + offsets[cursor] - offsets[first];
    static int previousFirst = 0;
    if (first != previousFirst) caretMotion.snap(caretX);
    else caretMotion.move(caretX, now);
    previousFirst = first;
    if (blink) canvas.drawFastVLine(caretMotion.value(now), 47, 19, p.accent);
    canvas.setTextDatum(TL_DATUM);
    canvas.setFont(&Plex::Regular10);
    canvas.setTextColor(p.muted);
    if (first) canvas.drawString("<", 2, 53);
    if (last < length) canvas.drawString(">", 232, 53);
    canvas.drawFastHLine(10, 72, 220, p.line);
    canvas.setFont(&Plex::SemiBold19);
    if (canvas.textWidth(result.c_str()) > 220) canvas.setFont(&Plex::SemiBold14);
    if (canvas.textWidth(result.c_str()) > 220) canvas.setFont(&Plex::Regular10);
    canvas.setTextColor(error != -1 ? p.warning : (dark ? p.ink : p.accent));
    canvas.setTextDatum(MR_DATUM);
    if (result.length() > CalcScreen::resultPageChars) {
        const int start = resultPage * CalcScreen::resultPageChars;
        canvas.setFont(&Plex::Regular10);
        canvas.drawString(result.substring(start, start + CalcScreen::resultPageChars), 230, 86 + resultOffset);
        canvas.drawString("Up/Down " + String(resultPage + 1) + "/" +
                          String(1 + (result.length()-1) / CalcScreen::resultPageChars), 230, 106);
    } else canvas.drawString(result, 230, 89 + resultOffset);
    canvas.setTextDatum(TL_DATUM);

}
