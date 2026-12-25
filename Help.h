#pragma once

namespace QuickHelp {
constexpr int panelWidth = 124;
constexpr int screenWidth = 240;
constexpr int screenHeight = 135;
constexpr uint32_t holdMs = 150;
constexpr uint32_t noticeMs = 1300;
constexpr uint32_t slideMs = 110;

enum Context { Expression, FunctionMenu, SettingsMenu, Navigation, Conversion, Units, GraphHelp, WifiHelp };

struct Overlay {
    void press(uint32_t now) {
        held = true;
        updatedAt = now;
        slide = max(slide, uint32_t(2));
        pressedAt = now;
        notice = false;
    }

    void release(uint32_t now) {
        held = false;
        notice = now - pressedAt < holdMs;
        shownAt = now;
    }

    bool update(uint32_t now) {
        const uint32_t elapsed = now - updatedAt;
        if (elapsed < 16) return false;
        updatedAt = now;
        const bool open = held;
        const uint32_t previousSlide = slide;
        slide = open ? min(slideMs, slide + min(elapsed, slideMs)) :
                       slide - min(slide, elapsed);
        if (notice) {
            notice = now - shownAt < noticeMs;
            return true;
        }
        return previousSlide != slide;
    }

    void draw(M5Canvas& canvas, Context context, uint16_t bg, uint16_t fg,
              uint16_t accent, uint32_t now) const {
        canvas.setFont(&Plex::SemiBold10);
        canvas.setTextSize(1);
        canvas.setTextDatum(TL_DATUM);
        if (slide) {
            const uint32_t eased = slide * (2 * slideMs - slide);
            const int x = screenWidth - panelWidth * eased / (slideMs * slideMs);
            canvas.fillRect(x, 0, panelWidth, screenHeight, bg);
            canvas.drawFastVLine(x, 0, screenHeight, accent);
            canvas.setTextColor(accent);
            static const char* const titles[] = {"Calculator", "Functions", "Settings", "Navigation", "Converter", "Units", "Graph", "Wi-Fi"};
            canvas.drawString(titles[context], x + 8, 7);
            canvas.setTextColor(fg);
            static const char* const rows[][7] = {
                {"Fn  Functions", "OK  Calculate", "< >  Move cursor", "Shift + Down  .", "Shift + Right  /", "DEL  Erase / unwrap", "Tab  Navigation"},
                {"Up / Down  Item", "< >  Category", "OK  Select", "Fn  Close", "Tab  Navigation", nullptr},
                {"< >  Group", "Up / Down  Option", "OK  Change", "Tab  Navigation", nullptr, nullptr, nullptr},
                {"< >  Move focus", "OK  Open", "Tab  Cancel", nullptr, nullptr, nullptr},
                {"Fn  Units", "OK  Convert", "< >  Move cursor", "Ctrl < >  Result", "Shift + Down  .", "DEL  Erase", "Tab  Navigation"},
                {"< >  Category", "Up / Down  Unit", "OK  From, then to", "Fn  Close", nullptr},
                {"OK  Plot", "Fn  Functions", "< >  Move cursor", "Hold Ctrl+arrows", "Ctrl +/-  Zoom", "DEL  Erase", "Tab  Navigation"},
                {"Up / Down  Field", "< >  Mode", "OK  Edit / save", "Esc  End edit", "DEL  Erase", "OK  Stop host", "Tab  Navigation"},
            };
            for (int i = 0; i < 7 && rows[context][i]; ++i)
                canvas.drawString(rows[context][i], x + 8, 24 + i * 15);
        }
        if (notice) {
            constexpr int x = 8, y = 5, width = panelWidth, height = 23;
            canvas.fillRoundRect(x, y, width, height, 4, bg);
            canvas.drawRoundRect(x, y, width, height, 4, accent);
            canvas.setTextColor(fg);
            canvas.drawString("Hold Opt for help", x + 7, y + 5);
            const uint32_t elapsed = min(noticeMs, now - shownAt);
            const int bar = (width - 10) * (noticeMs - elapsed) / noticeMs;
            if (bar) canvas.drawFastHLine(x + 5, y + height - 4, bar, accent);
        }
    }

private:
    bool held = false, notice = false;
    uint32_t pressedAt = 0, shownAt = 0, updatedAt = 0, slide = 0;
};
}
