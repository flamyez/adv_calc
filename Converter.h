#pragma once

#include <Arduino.h>
#include <math.h>
#include <stdlib.h>

struct V2ConvUnit {
    const char* label;
    double scale;
};

struct V2ConvCategory {
    const char* title;
    V2ConvUnit units[7];
    int count;
};

static constexpr double converterPi = 3.14159265358979323846;
static constexpr int converterTemperature = 2;
static constexpr V2ConvCategory converterCategories[] = {
    {"Length", {{"KM", 1000}, {"M", 1}, {"CM", 0.01}, {"MM", 0.001}, {"MI", 1609.344}, {"FT", 0.3048}}, 6},
    {"Mass", {{"KG", 1}, {"G", 0.001}, {"LB", 0.45359237}, {"OZ", 0.028349523}}, 4},
    {"Temp", {{"C", 0}, {"F", 0}, {"K", 0}}, 3},
    {"Volume", {{"L", 1}, {"ML", 0.001}, {"GAL", 3.785411784}}, 3},
    {"Time", {{"S", 1}, {"MIN", 60}, {"H", 3600}, {"DAY", 86400}}, 4},
    {"Area", {{"M2", 1}, {"KM2", 1e6}, {"CM2", 1e-4}, {"HA", 10000}, {"ACRE", 4046.8564224}, {"FT2", 0.09290304}}, 6},
    {"Press", {{"PA", 1}, {"KPA", 1000}, {"BAR", 100000}, {"ATM", 101325}, {"PSI", 6894.757293}}, 5},
    {"Energy", {{"J", 1}, {"KJ", 1000}, {"CAL", 4.184}, {"WH", 3600}, {"KWH", 3.6e6}}, 5},
    {"Power", {{"W", 1}, {"KW", 1000}, {"HP", 745.699872}}, 3},
    {"Angle", {{"DEG", converterPi / 180}, {"RAD", 1}, {"GRAD", converterPi / 200}, {"TURN", 2 * converterPi}}, 4},
    {"Data", {{"B", 1}, {"KB", 1000}, {"MB", 1e6}, {"GB", 1e9}, {"KIB", 1024}, {"MIB", 1048576}, {"GIB", 1073741824}}, 7},
};

static constexpr int converterCategoryCount = sizeof(converterCategories) / sizeof(converterCategories[0]);

struct V2Converter {
    String input, result;
    int cursor = 0, resultScroll = 0;
    int category = 0, from = 0, to = 1;
    bool menuOpen = false;
    int menuCategory = 0, menuUnit = 0, menuSource = -1;

    bool resultAnimationPending = false;

    void calculate() {
        resultAnimationPending = input.length() > 0;
        resultScroll = 0;
        result = "";
        if (input.length() == 0) return;

        const char* start = input.c_str();
        char* end;
        double value = strtod(start, &end);
        if (end == start || *end || !isfinite(value)) {
            result = "error";
            return;
        }

        if (category == converterTemperature) {
            if (from == 1) value = (value - 32.0) * (5.0 / 9.0);
            if (from == 2) value -= 273.15;
            if (to == 1) value = value * (9.0 / 5.0) + 32.0;
            if (to == 2) value += 273.15;
        } else {
            const auto& units = converterCategories[category].units;
            value *= units[from].scale / units[to].scale;
        }

        if (!isfinite(value)) {
            result = "error";
            return;
        }
        char buffer[32];
        snprintf(buffer, sizeof(buffer), "%.15g", value == 0 ? 0.0 : value);
        result = buffer;
    }

    void edit(char key, bool live) {
        if (key == ',') {
            if (cursor > 0) --cursor;
            return;
        }
        if (key == '/') {
            if (cursor < (int)input.length()) ++cursor;
            return;
        }

        if (input.length() >= 128) return;
        if (key == '>') key = '.';
        const char first = input.length() ? input[0] : '\0';
        const bool hasSign = first == '-' || first == '+';
        if (key == '+' || key == '-') {
            if (cursor != 0 || hasSign) return;
        } else {
            if (cursor == 0 && hasSign) return;
            if (key == '.') {
                if (input.indexOf('.') >= 0) return;
            } else if (key < '0' || key > '9') {
                return;
            }
        }

        input = input.substring(0, cursor) + String(key) + input.substring(cursor);
        ++cursor;
        refresh(live);
    }

    void backspace(bool live) {
        if (cursor == 0) return;
        input.remove(cursor - 1, 1);
        --cursor;
        refresh(live);
    }

    void scrollResult(int step, int last) {
        resultScroll = constrain(resultScroll + step, 0, last);
    }

    void closeMenu() {
        menuOpen = false;
        menuSource = -1;
    }

    void toggleMenu() {
        if (menuOpen) {
            closeMenu();
            return;
        }
        menuOpen = true;
        menuCategory = category;
        menuUnit = from;
        menuSource = -1;
    }

    void navigateMenu(char key) {
        if (key == ',' || key == '/') {
            const int step = key == ',' ? -1 : 1;
            menuCategory = (menuCategory + step + converterCategoryCount) % converterCategoryCount;
            menuUnit = 0;
            menuSource = -1;
        } else if (key == ';' || key == '.') {
            const int step = key == ';' ? -1 : 1;
            const int count = converterCategories[menuCategory].count;
            menuUnit = (menuUnit + step + count) % count;
        }
    }

    void selectUnit(bool live) {
        if (menuSource < 0) {
            menuSource = menuUnit;
            return;
        }
        if (menuSource == menuUnit) return;
        category = menuCategory;
        from = menuSource;
        to = menuUnit;
        closeMenu();
        refresh(live);
    }

    void refresh(bool live) {
        if (live) {
            calculate();
        } else {
            result = "";
            resultScroll = 0;
        }
    }
};


