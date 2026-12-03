#include "gfx/events.h"

#include <qjs/object.h>

#include <string>

namespace qianjs::gfx {

namespace {

const char* mouse_button_name(Uint8 b) {
    switch (b) {
    case SDL_BUTTON_LEFT:
        return "left";
    case SDL_BUTTON_MIDDLE:
        return "middle";
    case SDL_BUTTON_RIGHT:
        return "right";
    case SDL_BUTTON_X1:
        return "x1";
    case SDL_BUTTON_X2:
        return "x2";
    default:
        return "unknown";
    }
}

std::string sdl_scancode_to_web_code(SDL_Scancode sc) {
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) {
        return std::string("Key") + static_cast<char>('A' + (sc - SDL_SCANCODE_A));
    }
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) {
        return std::string("Digit") + static_cast<char>('1' + (sc - SDL_SCANCODE_1));
    }
    if (sc == SDL_SCANCODE_0) {
        return "Digit0";
    }
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) {
        return "F" + std::to_string(1 + (sc - SDL_SCANCODE_F1));
    }
    switch (sc) {
    case SDL_SCANCODE_LEFT:
        return "ArrowLeft";
    case SDL_SCANCODE_RIGHT:
        return "ArrowRight";
    case SDL_SCANCODE_UP:
        return "ArrowUp";
    case SDL_SCANCODE_DOWN:
        return "ArrowDown";
    case SDL_SCANCODE_SPACE:
        return "Space";
    case SDL_SCANCODE_RETURN:
        return "Enter";
    case SDL_SCANCODE_ESCAPE:
        return "Escape";
    case SDL_SCANCODE_BACKSPACE:
        return "Backspace";
    case SDL_SCANCODE_TAB:
        return "Tab";
    case SDL_SCANCODE_LSHIFT:
        return "ShiftLeft";
    case SDL_SCANCODE_RSHIFT:
        return "ShiftRight";
    case SDL_SCANCODE_LCTRL:
        return "ControlLeft";
    case SDL_SCANCODE_RCTRL:
        return "ControlRight";
    case SDL_SCANCODE_LALT:
        return "AltLeft";
    case SDL_SCANCODE_RALT:
        return "AltRight";
    case SDL_SCANCODE_LGUI:
        return "MetaLeft";
    case SDL_SCANCODE_RGUI:
        return "MetaRight";
    case SDL_SCANCODE_CAPSLOCK:
        return "CapsLock";
    case SDL_SCANCODE_INSERT:
        return "Insert";
    case SDL_SCANCODE_DELETE:
        return "Delete";
    case SDL_SCANCODE_HOME:
        return "Home";
    case SDL_SCANCODE_END:
        return "End";
    case SDL_SCANCODE_PAGEUP:
        return "PageUp";
    case SDL_SCANCODE_PAGEDOWN:
        return "PageDown";
    case SDL_SCANCODE_MINUS:
        return "Minus";
    case SDL_SCANCODE_EQUALS:
        return "Equal";
    case SDL_SCANCODE_LEFTBRACKET:
        return "BracketLeft";
    case SDL_SCANCODE_RIGHTBRACKET:
        return "BracketRight";
    case SDL_SCANCODE_BACKSLASH:
        return "Backslash";
    case SDL_SCANCODE_SEMICOLON:
        return "Semicolon";
    case SDL_SCANCODE_APOSTROPHE:
        return "Quote";
    case SDL_SCANCODE_GRAVE:
        return "Backquote";
    case SDL_SCANCODE_COMMA:
        return "Comma";
    case SDL_SCANCODE_PERIOD:
        return "Period";
    case SDL_SCANCODE_SLASH:
        return "Slash";
    default: {
        const char* name = SDL_GetScancodeName(sc);
        return name ? std::string(name) : std::string();
    }
    }
}

} // namespace

qjs::Value sdl_event_to_value(qjs::Engine& engine, const SDL_Event& e) {
    switch (e.type) {
    case SDL_EVENT_QUIT:
        return engine.object().set("type", "quit").build();
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return engine.object().set("type", "close").build();
    case SDL_EVENT_WINDOW_RESIZED:
        return engine.object()
            .set("type", "resize")
            .set("width", static_cast<int64_t>(e.window.data1))
            .set("height", static_cast<int64_t>(e.window.data2))
            .build();
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP: {
        const char* t = e.type == SDL_EVENT_KEY_DOWN ? "keydown" : "keyup";
        const char* kn = SDL_GetKeyName(e.key.key);
        if (!kn) {
            kn = "";
        }
        return engine.object()
            .set("type", t)
            .set("repeat", e.key.repeat)
            .set("scancode", static_cast<int64_t>(e.key.scancode))
            .set("sym", static_cast<int64_t>(e.key.key))
            .set("mod", static_cast<int64_t>(e.key.mod))
            .set("key", kn)
            .set("code", sdl_scancode_to_web_code(e.key.scancode))
            .build();
    }
    case SDL_EVENT_MOUSE_MOTION:
        return engine.object()
            .set("type", "mousemove")
            .set("x", e.motion.x)
            .set("y", e.motion.y)
            .set("dx", e.motion.xrel)
            .set("dy", e.motion.yrel)
            .set("which", static_cast<int64_t>(e.motion.which))
            .build();
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP: {
        const char* t = e.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? "mousedown" : "mouseup";
        return engine.object()
            .set("type", t)
            .set("button", mouse_button_name(e.button.button))
            .set("buttonId", static_cast<int64_t>(e.button.button))
            .set("x", e.button.x)
            .set("y", e.button.y)
            .set("clicks", static_cast<int64_t>(e.button.clicks))
            .set("which", static_cast<int64_t>(e.button.which))
            .build();
    }
    case SDL_EVENT_MOUSE_WHEEL:
        return engine.object()
            .set("type", "mousewheel")
            .set("x", e.wheel.x)
            .set("y", e.wheel.y)
            .set("direction", static_cast<int64_t>(e.wheel.direction))
            .set("which", static_cast<int64_t>(e.wheel.which))
            .build();
    default:
        return engine.nullValue();
    }
}

qjs::Value events_to_value(qjs::Engine& engine, const std::vector<SDL_Event>& events, Uint32 window_id) {
    auto arr = engine.array();
    for (const SDL_Event& e : events) {
        if (window_id != 0 && e.type != SDL_EVENT_QUIT) {
            const Uint32 wid = sdl_event_window_id(e);
            if (wid != 0 && wid != window_id) {
                continue;
            }
        }
        qjs::Value item = sdl_event_to_value(engine, e);
        if (item.isNull()) {
            continue;
        }
        arr.push(std::move(item));
    }
    return arr.build();
}

qjs::Value is_key_down_value(qjs::Engine& engine, bool null_mode, const qjs::Value& key_arg) {
    if (null_mode) {
        return engine.boolValue(false);
    }
    SDL_Keycode key = SDLK_UNKNOWN;
    if (auto n = key_arg.toInt32(); n.success) {
        key = static_cast<SDL_Keycode>(n.value);
    } else if (auto s = key_arg.toString(); s.success) {
        key = SDL_GetKeyFromName(s.value.c_str());
    }
    const SDL_Scancode sc = SDL_GetScancodeFromKey(key, nullptr);
    const bool* st = SDL_GetKeyboardState(nullptr);
    if (sc == SDL_SCANCODE_UNKNOWN || !st) {
        return engine.boolValue(false);
    }
    return engine.boolValue(st[sc]);
}

} // namespace qianjs::gfx
