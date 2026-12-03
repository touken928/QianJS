#pragma once

struct NVGcontext;

#include <cstdint>
#include <string>
#include <vector>

namespace qianjs::gfx {

class ImageStore;

enum class DrawOp : uint8_t {
    ClearRect,
    FillRect,
    StrokeRect,
    BeginPath,
    MoveTo,
    LineTo,
    Arc,
    QuadTo,
    BezierTo,
    Rect,
    ClosePath,
    Fill,
    Stroke,
    Save,
    Restore,
    Translate,
    Rotate,
    Scale,
    SetTransform,
    ResetTransform,
    GlobalAlpha,
    FillText,
    StrokeText,
    DrawImage,
};

enum class TextAlign : uint8_t {
    Left,
    Center,
    Right,
};

enum class TextBaseline : uint8_t {
    Top,
    Middle,
    Alphabetic,
    Bottom,
};

struct Color4 {
    float r = 0;
    float g = 0;
    float b = 0;
    float a = 1;
};

/** Retained Canvas 2D draw commands; replayed with NanoVG on present. */
class DrawList {
public:
    void reset();

    void set_fill_style(const Color4& c);
    void set_stroke_style(const Color4& c);
    void set_line_width(float w);
    void set_global_alpha(float alpha);
    void set_text_align(TextAlign align);
    void set_text_baseline(TextBaseline baseline);

    void clear_rect(float x, float y, float w, float h);
    void fill_rect(float x, float y, float w, float h);
    void stroke_rect(float x, float y, float w, float h);

    void begin_path();
    void move_to(float x, float y);
    void line_to(float x, float y);
    void arc(float cx, float cy, float r, float start_angle, float end_angle, bool ccw);
    void quadratic_curve_to(float cpx, float cpy, float x, float y);
    void bezier_curve_to(float cp1x, float cp1y, float cp2x, float cp2y, float x, float y);
    void rect(float x, float y, float w, float h);
    void close_path();
    void fill();
    void stroke();

    void save();
    void restore();
    void translate(float tx, float ty);
    void rotate(float rad);
    void scale(float sx, float sy);
    void set_transform(float a, float b, float c, float d, float e, float f);
    void reset_transform();

    void fill_text(float x, float y, const std::string& text, float font_size);
    void stroke_text(float x, float y, const std::string& text, float font_size);
    void draw_image(uint64_t image_id, float sx, float sy, float sw, float sh,
                    float dx, float dy, float dw, float dh, bool smooth);

    void execute(NVGcontext* vg, ImageStore* images, int font_face,
                 float fb_width, float fb_height, float pixel_ratio) const;

private:
    struct DrawCommand {
        DrawOp op = DrawOp::ClearRect;
        float a = 0;
        float b = 0;
        float c = 0;
        float d = 0;
        float e = 0;
        float f = 0;
        float x = 0;
        float y = 0;
        bool flag = false;
        uint64_t image_id = 0;
        Color4 fill{};
        Color4 stroke{};
        float line_width = 1.0f;
        float global_alpha = 1.0f;
        TextAlign text_align = TextAlign::Left;
        TextBaseline text_baseline = TextBaseline::Alphabetic;
        std::string text;
        float font_size = 16.0f;
    };

    Color4 fill_style_{0, 0, 0, 1};
    Color4 stroke_style_{0, 0, 0, 1};
    float line_width_ = 1.0f;
    float global_alpha_ = 1.0f;
    float frame_start_alpha_ = 1.0f;
    TextAlign text_align_ = TextAlign::Left;
    TextBaseline text_baseline_ = TextBaseline::Alphabetic;

    std::vector<DrawCommand> commands_;
};

} // namespace qianjs::gfx
