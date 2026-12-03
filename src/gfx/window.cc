#include "gfx/window.h"

#include "gfx/events.h"
#include "gfx/image.h"

#if defined(__APPLE__)
#define GL_SILENCE_DEPRECATION 1
#include <OpenGL/gl3.h>
#else
#include <SDL3/SDL_opengl.h>
#endif

#include "nanovg.h"

#define NANOVG_GL3 1
#include "nanovg_gl.h" // NOLINT: GL3 API only; implementation in nanovg_gl.cc

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace qianjs::gfx {

int PlatformCanvas::sdl_video_refcount_ = 0;

bool PlatformCanvas::env_null_ui_enabled() {
    const char* v = std::getenv("QIANJS_NULL_UI");
    return v && v[0] != '\0' && v[0] != '0';
}

bool PlatformCanvas::init(int w, int h, const std::string& title) {
    destroy();
    if (w <= 0 || h <= 0) {
        return false;
    }

    null_mode_ = env_null_ui_enabled();
    w_ = w;
    h_ = h;
    inited_ = true;
    dirty_ = false;
    draws_.reset();

    if (null_mode_) {
        return true;
    }

    if (sdl_video_refcount_ == 0) {
        if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
            inited_ = false;
            return false;
        }
    }
    ++sdl_video_refcount_;

#if defined(__APPLE__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, SDL_GL_CONTEXT_FORWARD_COMPATIBLE_FLAG);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
#endif
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    window_ = SDL_CreateWindow(title.c_str(), w, h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_RESIZABLE);
    if (!window_) {
        destroy();
        return false;
    }

    sdl_window_id_ = SDL_GetWindowID(window_);
    gl_context_ = SDL_GL_CreateContext(window_);
    if (!gl_context_) {
        destroy();
        return false;
    }
    SDL_GL_MakeCurrent(window_, gl_context_);
    SDL_GL_SetSwapInterval(0);

    if (!ensure_nvg()) {
        destroy();
        return false;
    }

    return true;
}

void PlatformCanvas::resize(int w, int h) {
    if (w <= 0 || h <= 0) {
        return;
    }
    w_ = w;
    h_ = h;
    if (window_ && !null_mode_) {
        SDL_SetWindowSize(window_, w, h);
    }
}

bool PlatformCanvas::ensure_nvg() {
    if (nvg_) {
        return true;
    }
    nvg_ = nvgCreateGL3(NVG_ANTIALIAS | NVG_STENCIL_STROKES);
    if (!nvg_) {
        return false;
    }

    const char* font_path = std::getenv("QIANJS_FONT");
#ifndef QIANJS_DEFAULT_FONT
#define QIANJS_DEFAULT_FONT ""
#endif
    if (!font_path || !font_path[0]) {
        font_path = QIANJS_DEFAULT_FONT;
    }
    if (font_path && font_path[0]) {
        font_face_ = nvgCreateFont(nvg_, "sans", font_path);
        if (font_face_ < 0) {
            font_face_ = -1;
        }
    }
    return true;
}

float PlatformCanvas::pixel_ratio() const {
    if (!window_) {
        return 1.0f;
    }
    int dw = 0;
    int dh = 0;
    SDL_GetWindowSizeInPixels(window_, &dw, &dh);
    if (w_ <= 0) {
        return 1.0f;
    }
    return static_cast<float>(dw) / static_cast<float>(w_);
}

void PlatformCanvas::destroy(ImageStore* images) {
    draws_.reset();
    font_face_ = -1;
    if (nvg_) {
        if (images) {
            images->release_context(nvg_);
        }
        nvgDeleteGL3(nvg_);
        nvg_ = nullptr;
    }
    if (gl_context_) {
        SDL_GL_DestroyContext(gl_context_);
        gl_context_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (!null_mode_ && inited_ && sdl_video_refcount_ > 0) {
        --sdl_video_refcount_;
        if (sdl_video_refcount_ == 0) {
            SDL_QuitSubSystem(SDL_INIT_VIDEO);
        }
    }
    null_mode_ = false;
    inited_ = false;
    dirty_ = false;
    w_ = 0;
    h_ = 0;
    sdl_window_id_ = 0;
}

void PlatformCanvas::present(ImageStore* images) {
    if (!inited_) {
        return;
    }
    if (null_mode_) {
        draws_.reset();
        dirty_ = false;
        return;
    }
    if (!window_ || !gl_context_ || !nvg_) {
        return;
    }
    SDL_GL_MakeCurrent(window_, gl_context_);
    int dw = w_;
    int dh = h_;
    SDL_GetWindowSizeInPixels(window_, &dw, &dh);
    glViewport(0, 0, dw, dh);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    const float ratio = pixel_ratio();
    draws_.execute(nvg_, images, font_face_, static_cast<float>(w_), static_cast<float>(h_), ratio);
    SDL_GL_SwapWindow(window_);
    draws_.reset();
    dirty_ = false;
}

qjs::Value PlatformCanvas::is_key_down_js(qjs::Engine& engine, const qjs::Value& key_arg) const {
    return is_key_down_value(engine, null_mode_, key_arg);
}

void PlatformCanvas::set_fill_style(const Color4& c, const std::string& css) {
    fill_style_ = c;
    fill_style_css_ = css;
    draws_.set_fill_style(c);
}

void PlatformCanvas::set_stroke_style(const Color4& c, const std::string& css) {
    stroke_style_ = c;
    stroke_style_css_ = css;
    draws_.set_stroke_style(c);
}

void PlatformCanvas::set_line_width(float w) {
    line_width_ = w;
    draws_.set_line_width(w);
}

void PlatformCanvas::set_font_size(float s) {
    font_size_ = s > 0 ? s : 16.0f;
}

void PlatformCanvas::set_font_css(const std::string& css) {
    font_css_ = css;
    const size_t px = css.find("px");
    if (px != std::string::npos) {
        size_t start = px;
        while (start > 0 && (std::isdigit(static_cast<unsigned char>(css[start - 1])) || css[start - 1] == '.')) {
            --start;
        }
        if (start < px) {
            try {
                set_font_size(std::stof(css.substr(start, px - start)));
            } catch (...) {
            }
        }
    }
}

void PlatformCanvas::set_global_alpha(float alpha) {
    global_alpha_ = std::clamp(alpha, 0.0f, 1.0f);
    draws_.set_global_alpha(global_alpha_);
}

void PlatformCanvas::set_text_align(const std::string& align) {
    if (align == "center") {
        text_align_ = align;
        draws_.set_text_align(TextAlign::Center);
    } else if (align == "right" || align == "end") {
        text_align_ = align;
        draws_.set_text_align(TextAlign::Right);
    } else if (align == "left" || align == "start") {
        text_align_ = align;
        draws_.set_text_align(TextAlign::Left);
    }
}

void PlatformCanvas::set_text_baseline(const std::string& baseline) {
    if (baseline == "top" || baseline == "hanging") {
        text_baseline_ = baseline;
        draws_.set_text_baseline(TextBaseline::Top);
    } else if (baseline == "middle") {
        text_baseline_ = baseline;
        draws_.set_text_baseline(TextBaseline::Middle);
    } else if (baseline == "bottom" || baseline == "ideographic") {
        text_baseline_ = baseline;
        draws_.set_text_baseline(TextBaseline::Bottom);
    } else if (baseline == "alphabetic" || baseline == "baseline") {
        text_baseline_ = baseline;
        draws_.set_text_baseline(TextBaseline::Alphabetic);
    }
}

uint64_t CanvasRegistry::create(int width, int height, const std::string& title) {
    const uint64_t id = next_id_++;
    auto canvas = std::make_unique<PlatformCanvas>();
    if (!canvas->init(width, height, title)) {
        return 0;
    }
    canvases_[id] = std::move(canvas);
    return id;
}

PlatformCanvas* CanvasRegistry::get(uint64_t id) {
    auto it = canvases_.find(id);
    return it == canvases_.end() ? nullptr : it->second.get();
}

const PlatformCanvas* CanvasRegistry::get(uint64_t id) const {
    auto it = canvases_.find(id);
    return it == canvases_.end() ? nullptr : it->second.get();
}

void CanvasRegistry::destroy(uint64_t id) {
    event_handlers_.erase(id);
    pending_events_.erase(id);
    auto it = canvases_.find(id);
    if (it != canvases_.end()) {
        if (it->second) {
            it->second->destroy(images_);
        }
        canvases_.erase(it);
    }
}

void CanvasRegistry::destroy_all() {
    event_handlers_.clear();
    pending_events_.clear();
    quit_requested_ = false;
    for (auto& [_, canvas] : canvases_) {
        if (canvas) {
            canvas->destroy(images_);
        }
    }
    canvases_.clear();
}

bool CanvasRegistry::all_null_mode() const {
    if (canvases_.empty()) {
        return false;
    }
    for (const auto& [_, canvas] : canvases_) {
        if (!canvas->null_mode()) {
            return false;
        }
    }
    return true;
}

void CanvasRegistry::set_event_handler(uint64_t canvas_id, qjs::Value handler) {
    if (!handler.valid() || handler.isUndefined() || handler.isNull()) {
        event_handlers_.erase(canvas_id);
        return;
    }
    event_handlers_[canvas_id] = std::move(handler);
}

uint64_t CanvasRegistry::find_canvas_id_for_event(const SDL_Event& e) const {
    if (e.type == SDL_EVENT_QUIT) {
        return 0;
    }
    const Uint32 wid = sdl_event_window_id(e);
    if (wid == 0) {
        return 0;
    }
    for (const auto& [id, canvas] : canvases_) {
        if (canvas->sdl_window_id() == wid) {
            return id;
        }
    }
    return 0;
}

void CanvasRegistry::dispatch_event(qjs::Engine& engine, uint64_t canvas_id, const SDL_Event& e) {
    auto it = event_handlers_.find(canvas_id);
    if (it != event_handlers_.end() && it->second.isFunction()) {
        qjs::Value ev_js = sdl_event_to_value(engine, e);
        if (!ev_js.isNull()) {
            (void)engine.call(it->second, ev_js);
        }
        return;
    }
    if (e.type != SDL_EVENT_QUIT) {
        pending_events_[canvas_id].push_back(e);
    }
}

void CanvasRegistry::pump_and_dispatch(qjs::Engine& engine) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) {
            quit_requested_ = true;
            std::vector<uint64_t> ids;
            ids.reserve(event_handlers_.size());
            for (const auto& [id, _] : event_handlers_) {
                ids.push_back(id);
            }
            for (uint64_t id : ids) {
                dispatch_event(engine, id, e);
            }
            continue;
        }
        const uint64_t id = find_canvas_id_for_event(e);
        if (id != 0) {
            if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                if (PlatformCanvas* c = get(id)) {
                    c->resize(e.window.data1, e.window.data2);
                }
            }
            dispatch_event(engine, id, e);
        }
    }
}

std::vector<SDL_Event> CanvasRegistry::take_events(uint64_t canvas_id) {
    auto it = pending_events_.find(canvas_id);
    if (it == pending_events_.end()) {
        return {};
    }
    std::vector<SDL_Event> out = std::move(it->second);
    pending_events_.erase(it);
    return out;
}

void CanvasRegistry::present_dirty() {
    for (const auto& [_, canvas] : canvases_) {
        if (canvas && canvas->dirty()) {
            canvas->present(images_);
        }
    }
}

} // namespace qianjs::gfx
