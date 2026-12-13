#pragma once

#include <stdint.h>

namespace clickdeck {

enum class NavAction : uint8_t {
    None = 0,
    Up,
    Down,
    Left,
    Right,
    Enter,
    Back,
    Backspace,
    Tab,
    Space,
    ToggleDim,     // Fn+C
    Screenshot,    // Fn+P
    ReturnBootHub, // Fn+Esc
    Char,
};

struct KeyInput {
    NavAction action = NavAction::None;
    char ch = 0;
    bool fn = false;
    bool ctrl = false;
    bool shift = false;
    bool opt = false;
};

// Pure helper mapping Cardputer-Adv key characters + modifiers to NavAction.
// Cardputer-Adv TCA8418 arrows are typically `;` (Up), `.` (Down), `,` (Left), `/` (Right)
// when Fn is held, or WASD / arrow chars directly when unshifted in nav contexts.
inline NavAction mapKeyAction(char raw, bool fn, bool ctrl, bool enter, bool del, bool tab, bool space) {
    if (enter) return NavAction::Enter;
    if (del) return NavAction::Backspace;
    if (tab) return NavAction::Tab;

    if (fn) {
        if (raw == 'c' || raw == 'C') return NavAction::ToggleDim;
        if (raw == 'p' || raw == 'P') return NavAction::Screenshot;
        if (raw == '`' || raw == 0x1B) return NavAction::ReturnBootHub;
        if (raw == ';') return NavAction::Up;
        if (raw == '.') return NavAction::Down;
        if (raw == ',') return NavAction::Left;
        if (raw == '/') return NavAction::Right;
    }

    if (raw == 0x1B || (raw == '`' && !ctrl)) return NavAction::Back;
    if (space || raw == ' ') return NavAction::Space;
    if (raw != 0) return NavAction::Char;
    return NavAction::None;
}

}  // namespace clickdeck
