#pragma once

#include "gfx/draw_list.h"

#include <qjs/engine.h>
#include <qjs/value.h>

#include <SDL3/SDL.h>

#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

struct NVGcontext;

namespace qianjs::gfx {

class ImageStore;

/** One SDL3 window + NanoVG context + retained draw list. */
class PlatformCanvas {
public:
    bool inited() const { return inited_; }
    int width() const { return w_; }
    int height() const { return h_; }
    Uint32 sdl_window_id() const { return sdl_window_id_; }

    bool init(int w, int h, const std::string& title);
    void resize(int w, int h);
    void destroy(ImageStore* images = nullptr);

    bool null_mode() const { return null_mode_; }
    static bool env_null_ui_enabled();

    DrawList& draw_list() { return draws_; }
    void present(ImageStore* images = nullptr);

    bool dirty() const { return dirty_; }
    void mark_dirty() { dirty_ = true; }

    qjs::Value is_key_down_js(qjs::Engine& engine, const qjs::Value& key_arg) const;

    void set_fill_style(const Color4& c, const std::string& css);
    void set_stroke_style(const Color4& c, const std::string& css);
    const Color4& fill_style() const { return fill_style_; }
    const Color4& stroke_style() const { return stroke_style_; }
    const std::string& fill_style_css() const { return fill_style_css_; }
    const std::string& stroke_style_css() const { return stroke_style_css_; }

    float line_width() const { return line_width_; }
    void set_line_width(float w);

    float font_size() const { return font_size_; }
    void set_font_size(float s);
    const std::string& font_css() const { return font_css_; }
    void set_font_css(const std::string& css);

    float global_alpha() const { return global_alpha_; }
    void set_global_alpha(float alpha);

    const std::string& text_align() const { return text_align_; }
    void set_text_align(const std::string& align);

    const std::string& text_baseline() const { return text_baseline_; }
    void set_text_baseline(const std::string& baseline);

    bool image_smoothing_enabled() const { return image_smoothing_enabled_; }
    void set_image_smoothing_enabled(bool enabled) { image_smoothing_enabled_ = enabled; }

private:
    bool ensure_nvg();
    float pixel_ratio() const;

    static int sdl_video_refcount_;

    bool inited_ = false;
    bool null_mode_ = false;
    bool dirty_ = false;
    SDL_Window* window_ = nullptr;
    SDL_GLContext gl_context_ = nullptr;
    NVGcontext* nvg_ = nullptr;
    int font_face_ = -1;
    int w_ = 0;
    int h_ = 0;
    Uint32 sdl_window_id_ = 0;
    DrawList draws_;
    Color4 fill_style_{0, 0, 0, 1};
    Color4 stroke_style_{0, 0, 0, 1};
    std::string fill_style_css_ = "#000000";
    std::string stroke_style_css_ = "#000000";
    float line_width_ = 1.0f;
    float font_size_ = 16.0f;
    std::string font_css_ = "16px sans-serif";
    float global_alpha_ = 1.0f;
    std::string text_align_ = "start";
    std::string text_baseline_ = "alphabetic";
    bool image_smoothing_enabled_ = true;
};

/** Owns all live canvases for the current runtime instance. */
class CanvasRegistry {
public:
    explicit CanvasRegistry(ImageStore* images = nullptr) : images_(images) {}

    uint64_t create(int width, int height, const std::string& title);
    PlatformCanvas* get(uint64_t id);
    const PlatformCanvas* get(uint64_t id) const;
    void destroy(uint64_t id);
    void destroy_all();

    bool has_open_canvases() const { return !canvases_.empty(); }
    bool all_null_mode() const;

    void set_event_handler(uint64_t canvas_id, qjs::Value handler);
    void pump_and_dispatch(qjs::Engine& engine);
    bool quit_requested() const { return quit_requested_; }

    std::vector<SDL_Event> take_events(uint64_t canvas_id);
    void present_dirty();

private:
    uint64_t find_canvas_id_for_event(const SDL_Event& e) const;
    void dispatch_event(qjs::Engine& engine, uint64_t canvas_id, const SDL_Event& e);

    ImageStore* images_ = nullptr;
    uint64_t next_id_ = 1;
    std::unordered_map<uint64_t, std::unique_ptr<PlatformCanvas>> canvases_;
    std::unordered_map<uint64_t, std::vector<SDL_Event>> pending_events_;
    std::unordered_map<uint64_t, qjs::Value> event_handlers_;
    bool quit_requested_ = false;
};

} // namespace qianjs::gfx
