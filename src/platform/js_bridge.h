#pragma once

#include <qjs/engine.h>
#include <qjs/value.h>

#include <SDL3/SDL.h>

#include <vector>

namespace qianjs::platform {

inline Uint32 sdl_event_window_id(const SDL_Event& e) {
    if (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST) {
        return e.window.windowID;
    }
    switch (e.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        return e.key.windowID;
    case SDL_EVENT_MOUSE_MOTION:
        return e.motion.windowID;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return e.button.windowID;
    case SDL_EVENT_MOUSE_WHEEL:
        return e.wheel.windowID;
    default:
        return 0;
    }
}

qjs::Value sdl_event_to_value(qjs::Engine& engine, const SDL_Event& e);
qjs::Value events_to_value(qjs::Engine& engine, const std::vector<SDL_Event>& events, Uint32 window_id = 0);
qjs::Value mouse_state_value(qjs::Engine& engine, bool null_mode, SDL_Window* window = nullptr);
qjs::Value mod_state_value(qjs::Engine& engine, bool null_mode);
qjs::Value is_key_down_value(qjs::Engine& engine, bool null_mode, const qjs::Value& key_arg);

} // namespace qianjs::platform
