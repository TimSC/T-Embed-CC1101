#pragma once

class RotaryTextEditor {
public:
    bool active() const { return editing; }

    void start(const char* value, const size_t maxLength, const char* choices)
    {
        finish();
        limit = min(maxLength, sizeof(edit) - 1);
        alphabet = choices;
        snprintf(edit, limit + 1, "%s", value);
        position = 0;
        boot = {};
        user = {};
        editing = true;
    }

    void finish()
    {
        memset(edit, 0, sizeof(edit));
        editing = false;
        error = nullptr;
    }

    bool update(const int32_t delta, const bool press, const bool back, const char* (*save)(const char*))
    {
        const auto bootAction = boot.update(g.encBtn, press);
        const auto userAction = user.update(g.usrBtn, back);
        if (!delta && bootAction == ButtonPress::None && userAction == ButtonPress::None) {
            return false;
        }
        error = nullptr;
        if (delta) {
            const int32_t count = strlen(alphabet);
            const char* found = edit[position] ? strchr(alphabet, edit[position]) : nullptr;
            const int32_t index = found ? found - alphabet : (delta > 0 ? count - 1 : 0);
            edit[position] = alphabet[(index + delta % count + count) % count];
        }
        if (bootAction == ButtonPress::Long) {
            error = save(edit);
            if (!error) {
                finish();
            }
        } else if (bootAction == ButtonPress::Short && edit[position] && position + 1 < limit) {
            ++position;
        } else if (userAction == ButtonPress::Long) {
            memset(edit + position, 0, sizeof(edit) - position);
        } else if (userAction == ButtonPress::Short) {
            if (position > 0) {
                --position;
            } else {
                finish();
            }
        }
        return true;
    }

    void draw(const char* title, const char* hint, const bool masked) const
    {
        drawPageHeader(title);
        gSubPageGfx.setTextColor(kUiMuted, kUiBg);
        gSubPageGfx.drawString(hint, 10, 32, 1);
        constexpr size_t columns = 24;
        constexpr size_t pageSize = 3 * columns;
        const size_t first = position / pageSize * pageSize;
        const size_t length = strlen(edit);
        for (size_t i = first; i < first + pageSize && (i < length || i <= position); ++i) {
            const size_t cell = i - first;
            const int16_t x = 10 + (cell % columns) * 12;
            const int16_t y = 48 + (cell / columns) * 21;
            const bool focused = i == position;
            const char glyph[] = {masked && !focused ? '*' : edit[i], '\0'};
            gSubPageGfx.setTextColor(focused ? TFT_CYAN : TFT_WHITE, kUiBg);
            gSubPageGfx.drawString(glyph, x, y, 2);
            if (focused) {
                gSubPageGfx.drawFastHLine(x, y + 16, 10, TFT_CYAN);
            }
        }
        gSubPageGfx.setTextColor(error ? TFT_ORANGE : kUiMuted, kUiBg);
        gSubPageGfx.drawString(error ? error : "HOLD BOOT=save  HOLD USER=erase from cursor", 10, 131, 1);
        drawPageFooter(position ? "TURN=char  BOOT=next  USER=prev" : "TURN=char  BOOT=next  USER=cancel");
    }

private:
    static constexpr uint32_t kHoldMs = 2000;

    struct ButtonPress {
        bool pending = false;

        enum Action : uint8_t { None, Short, Long };

        Action update(const Btn& button, const bool pressed)
        {
            pending |= pressed;
            if (!pending || (button.pressed && millis() - button.lastChangeMs < kHoldMs)) {
                return None;
            }
            pending = false;
            return button.pressed ? Long : Short;
        }
    };

    ButtonPress boot;
    ButtonPress user;
    char edit[128]{};
    size_t position = 0;
    size_t limit = 0;
    const char* alphabet = nullptr;
    const char* error = nullptr;
    bool editing = false;
};
