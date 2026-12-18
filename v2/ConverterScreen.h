#pragma once

#include "Converter.h"
#include "Screen.h"

inline int converterLastScroll(M5Canvas& canvas, const V2Converter& state) {
    canvas.setFont(&Plex::SemiBold19);
    const char* target = converterCategories[state.category].units[state.to].label;
    const int valueX = 230 - canvas.textWidth(target) - canvas.textWidth(" ");
    if (canvas.textWidth("= " + state.result) <= valueX - 10) return 0;
    int start = 0;
    while (start < (int)state.result.length() && canvas.textWidth(state.result.substring(start)) > valueX - 26)
        ++start;
    return start;
}

inline void drawConverter(M5Canvas& canvas, const V2Converter& state,
                          bool blink, bool dark, bool degrees, int battery,
                          CalcScreen::Motion& caretMotion, int& previousFirst, uint32_t now,
                          int insertedStart, int insertedEnd, int glyphOffset, int resultOffset) {
    const auto& palette = CalcScreen::current;
    const auto& category = converterCategories[state.category];
    const char* source = category.units[state.from].label;
    const char* target = category.units[state.to].label;
    CalcScreen::header(canvas, palette, degrees, battery);

    canvas.setFont(&Plex::Regular10);
    canvas.setTextDatum(TR_DATUM);
    canvas.setTextColor(palette.muted);
    canvas.drawString(String(source) + " / " + target, 230, 26);

    canvas.setFont(&Plex::SemiBold19);
    canvas.setTextDatum(ML_DATUM);
    const int inputWidth = 213 - canvas.textWidth(source);
    const int length = state.input.length();
    const int cursor = state.cursor;
    int first = 0;
    while (first < cursor &&
           canvas.textWidth(state.input.substring(first, min(length, cursor + 1))) > inputWidth) {
        ++first;
    }
    int last = min(length, cursor + 1);
    while (last < length && canvas.textWidth(state.input.substring(first, last + 1)) <= inputWidth) {
        ++last;
    }
    const String visibleInput = state.input.substring(first, last);
    canvas.setTextColor(palette.ink);
    const int animatedFirst = max(first, insertedStart);
    const int animatedLast = min(last, insertedEnd);
    if (glyphOffset && animatedFirst < animatedLast) {
        canvas.drawString(state.input.substring(first, animatedFirst), 10, 57);
        canvas.drawString(state.input.substring(animatedFirst, animatedLast),
                          10 + canvas.textWidth(state.input.substring(first, animatedFirst)), 57 + glyphOffset);
        canvas.drawString(state.input.substring(animatedLast, last),
                          10 + canvas.textWidth(state.input.substring(first, animatedLast)), 57);
    } else {
        canvas.drawString(visibleInput, 10, 57);
    }
    const int caretX = 10 + canvas.textWidth(state.input.substring(first, cursor));
    if (previousFirst != first) caretMotion.snap(caretX);
    else caretMotion.move(caretX, now);
    previousFirst = first;
    if (blink && !state.menuOpen) {
        canvas.drawFastVLine(caretMotion.value(now), 47, 19, palette.accent);
    }
    canvas.setTextColor(palette.accent);
    canvas.drawString(source, 17 + canvas.textWidth(visibleInput), 57);
    canvas.setFont(&Plex::Regular10);
    canvas.setTextColor(palette.muted);
    if (first > 0) canvas.drawString("<", 2, 57);
    if (last < length) canvas.drawString(">", 232, 57);

    canvas.drawFastHLine(10, 72, 220, palette.line);
    const int resultY = 89 + resultOffset;
    if (state.result == "error") {
        canvas.setFont(&Plex::SemiBold19);
        canvas.setTextDatum(MR_DATUM);
        canvas.setTextColor(palette.warning);
        canvas.drawString(state.result, 230, resultY);
    } else if (state.result.length() == 0) {
        canvas.setFont(&Plex::SemiBold19);
        canvas.setTextDatum(MR_DATUM);
        canvas.setTextColor(palette.muted);
        canvas.drawString(target, 230, 89);
    } else {
        canvas.setFont(&Plex::SemiBold19);
        canvas.setTextDatum(MR_DATUM);
        const int targetX = 230 - canvas.textWidth(target);
        const int valueX = targetX - canvas.textWidth(" ");
        const int end = state.result.length();
        int first = 0;
        int last = end;
        const bool needsScroll = canvas.textWidth("= " + state.result) > valueX - 10;
        if (needsScroll) {
            first = state.resultScroll;
            while (last > first && canvas.textWidth(state.result.substring(first, last)) > valueX - 26)
                --last;
            canvas.setFont(&Plex::Regular10);
            canvas.setTextColor(palette.muted);
            canvas.setTextDatum(ML_DATUM);
            if (first > 0) canvas.drawString("<", 10, resultY);
            canvas.setTextDatum(MR_DATUM);
            if (last < end) canvas.drawString(">", 237, resultY);
            canvas.setFont(&Plex::SemiBold19);
        }
        const String visibleResult = state.result.substring(first, last);
        canvas.setTextColor(dark ? palette.ink : palette.accent);
        canvas.drawString(visibleResult, valueX, resultY);
        canvas.setTextColor(palette.accent);
        if (!needsScroll) canvas.drawString("=", valueX - canvas.textWidth(visibleResult) - 11, resultY);
        canvas.drawString(target, 230, resultY);
    }
    canvas.setTextDatum(TL_DATUM);
}

inline void drawConverterPicker(M5Canvas& canvas, const V2Converter& state, bool dark, int panelX) {
    const auto& palette = CalcScreen::current;
    constexpr int panelWidth = 124;
    constexpr int rowsTop = 43;
    constexpr int rowHeight = 17;
    constexpr int visibleRows = 4;
    canvas.fillRect(panelX, 21, panelWidth, 94, palette.bar);
    canvas.drawFastVLine(panelX, 21, 94, palette.line);
    canvas.drawFastHLine(panelX + 1, 40, panelWidth - 1, palette.line);

    canvas.setFont(&Plex::SemiBold10);
    canvas.setTextDatum(MC_DATUM);
    canvas.setTextColor(palette.accent);
    const auto& category = converterCategories[state.menuCategory];
    canvas.drawString(category.title, panelX + panelWidth / 2, 30);
    canvas.setTextColor(palette.muted);
    if (state.menuSource < 0) {
        canvas.drawString("<", panelX + 10, 30);
        canvas.drawString(">", panelX + panelWidth - 10, 30);
    }

    const int first = max(0, state.menuUnit - visibleRows + 1);
    const int last = min(category.count, first + visibleRows);
    const uint16_t selectedFill = dark ? 0x3904 : 0xD6BA;
    canvas.setTextDatum(ML_DATUM);
    for (int unit = first; unit < last; ++unit) {
        const int y = rowsTop + (unit - first) * rowHeight;
        const bool selected = unit == state.menuUnit;
        const bool source = unit == state.menuSource;
        if (source || selected) {
            canvas.fillRoundRect(panelX + 5, y, panelWidth - 14, rowHeight - 1, 4,
                                 source ? palette.line : selectedFill);
        }
        if (selected) {
            canvas.drawRoundRect(panelX + 5, y, panelWidth - 14, rowHeight - 1, 4, palette.accent);
        }
        canvas.setTextColor(source ? palette.muted : palette.ink);
        canvas.drawString(category.units[unit].label, panelX + 12, y + rowHeight / 2);
    }
    if (category.count > visibleRows) {
        const int trackHeight = visibleRows * rowHeight;
        const int thumbHeight = trackHeight * visibleRows / category.count;
        const int thumbY = rowsTop + (trackHeight - thumbHeight) * first / (category.count - visibleRows);
        canvas.drawFastVLine(panelX + panelWidth - 4, rowsTop, trackHeight, palette.line);
        canvas.drawFastVLine(panelX + panelWidth - 4, thumbY, thumbHeight, palette.muted);
    }
    canvas.setTextDatum(TL_DATUM);
}
