#include "gfx/draw_list.h"

#include "gfx/image.h"
#include "nanovg.h"

#include <algorithm>

namespace qianjs::gfx {

namespace {

NVGcolor to_nvg(const Color4& c) {
    return nvgRGBA(static_cast<unsigned char>(std::clamp(c.r, 0.0f, 1.0f) * 255.0f),
        static_cast<unsigned char>(std::clamp(c.g, 0.0f, 1.0f) * 255.0f),
        static_cast<unsigned char>(std::clamp(c.b, 0.0f, 1.0f) * 255.0f),
        static_cast<unsigned char>(std::clamp(c.a, 0.0f, 1.0f) * 255.0f));
}

int to_nvg_align(TextAlign h, TextBaseline v) {
    int flags = 0;
    switch (h) {
    case TextAlign::Left:
        flags |= NVG_ALIGN_LEFT;
        break;
    case TextAlign::Center:
        flags |= NVG_ALIGN_CENTER;
        break;
    case TextAlign::Right:
        flags |= NVG_ALIGN_RIGHT;
        break;
    }
    switch (v) {
    case TextBaseline::Top:
        flags |= NVG_ALIGN_TOP;
        break;
    case TextBaseline::Middle:
        flags |= NVG_ALIGN_MIDDLE;
        break;
    case TextBaseline::Alphabetic:
        flags |= NVG_ALIGN_BASELINE;
        break;
    case TextBaseline::Bottom:
        flags |= NVG_ALIGN_BOTTOM;
        break;
    }
    return flags;
}

} // namespace

void DrawList::reset() {
    commands_.clear();
    frame_start_alpha_ = global_alpha_;
}

void DrawList::set_fill_style(const Color4& c) {
    fill_style_ = c;
}

void DrawList::set_stroke_style(const Color4& c) {
    stroke_style_ = c;
}

void DrawList::set_line_width(float w) {
    line_width_ = w;
}

void DrawList::set_global_alpha(float alpha) {
    global_alpha_ = std::clamp(alpha, 0.0f, 1.0f);
    DrawCommand cmd;
    cmd.op = DrawOp::GlobalAlpha;
    cmd.global_alpha = global_alpha_;
    commands_.push_back(std::move(cmd));
}

void DrawList::set_text_align(TextAlign align) {
    text_align_ = align;
}

void DrawList::set_text_baseline(TextBaseline baseline) {
    text_baseline_ = baseline;
}

void DrawList::clear_rect(float x, float y, float w, float h) {
    DrawCommand cmd;
    cmd.op = DrawOp::ClearRect;
    cmd.a = x;
    cmd.b = y;
    cmd.c = w;
    cmd.d = h;
    commands_.push_back(std::move(cmd));
}

void DrawList::fill_rect(float x, float y, float w, float h) {
    DrawCommand cmd;
    cmd.op = DrawOp::FillRect;
    cmd.a = x;
    cmd.b = y;
    cmd.c = w;
    cmd.d = h;
    cmd.fill = fill_style_;
    commands_.push_back(std::move(cmd));
}

void DrawList::stroke_rect(float x, float y, float w, float h) {
    DrawCommand cmd;
    cmd.op = DrawOp::StrokeRect;
    cmd.a = x;
    cmd.b = y;
    cmd.c = w;
    cmd.d = h;
    cmd.stroke = stroke_style_;
    cmd.line_width = line_width_;
    commands_.push_back(std::move(cmd));
}

void DrawList::begin_path() {
    DrawCommand cmd;
    cmd.op = DrawOp::BeginPath;
    commands_.push_back(std::move(cmd));
}

void DrawList::move_to(float x, float y) {
    DrawCommand cmd;
    cmd.op = DrawOp::MoveTo;
    cmd.a = x;
    cmd.b = y;
    commands_.push_back(std::move(cmd));
}

void DrawList::line_to(float x, float y) {
    DrawCommand cmd;
    cmd.op = DrawOp::LineTo;
    cmd.a = x;
    cmd.b = y;
    commands_.push_back(std::move(cmd));
}

void DrawList::arc(float cx, float cy, float r, float start_angle, float end_angle, bool ccw) {
    DrawCommand cmd;
    cmd.op = DrawOp::Arc;
    cmd.a = cx;
    cmd.b = cy;
    cmd.c = r;
    cmd.d = start_angle;
    cmd.e = end_angle;
    cmd.flag = ccw;
    commands_.push_back(std::move(cmd));
}

void DrawList::quadratic_curve_to(float cpx, float cpy, float x, float y) {
    DrawCommand cmd;
    cmd.op = DrawOp::QuadTo;
    cmd.a = cpx;
    cmd.b = cpy;
    cmd.c = x;
    cmd.d = y;
    commands_.push_back(std::move(cmd));
}

void DrawList::bezier_curve_to(float cp1x, float cp1y, float cp2x, float cp2y, float x, float y) {
    DrawCommand cmd;
    cmd.op = DrawOp::BezierTo;
    cmd.a = cp1x;
    cmd.b = cp1y;
    cmd.c = cp2x;
    cmd.d = cp2y;
    cmd.e = x;
    cmd.f = y;
    commands_.push_back(std::move(cmd));
}

void DrawList::rect(float x, float y, float w, float h) {
    DrawCommand cmd;
    cmd.op = DrawOp::Rect;
    cmd.a = x;
    cmd.b = y;
    cmd.c = w;
    cmd.d = h;
    commands_.push_back(std::move(cmd));
}

void DrawList::close_path() {
    DrawCommand cmd;
    cmd.op = DrawOp::ClosePath;
    commands_.push_back(std::move(cmd));
}

void DrawList::fill() {
    DrawCommand cmd;
    cmd.op = DrawOp::Fill;
    cmd.fill = fill_style_;
    commands_.push_back(std::move(cmd));
}

void DrawList::stroke() {
    DrawCommand cmd;
    cmd.op = DrawOp::Stroke;
    cmd.stroke = stroke_style_;
    cmd.line_width = line_width_;
    commands_.push_back(std::move(cmd));
}

void DrawList::save() {
    DrawCommand cmd;
    cmd.op = DrawOp::Save;
    commands_.push_back(std::move(cmd));
}

void DrawList::restore() {
    DrawCommand cmd;
    cmd.op = DrawOp::Restore;
    commands_.push_back(std::move(cmd));
}

void DrawList::translate(float tx, float ty) {
    DrawCommand cmd;
    cmd.op = DrawOp::Translate;
    cmd.a = tx;
    cmd.b = ty;
    commands_.push_back(std::move(cmd));
}

void DrawList::rotate(float rad) {
    DrawCommand cmd;
    cmd.op = DrawOp::Rotate;
    cmd.a = rad;
    commands_.push_back(std::move(cmd));
}

void DrawList::scale(float sx, float sy) {
    DrawCommand cmd;
    cmd.op = DrawOp::Scale;
    cmd.a = sx;
    cmd.b = sy;
    commands_.push_back(std::move(cmd));
}

void DrawList::set_transform(float a, float b, float c, float d, float e, float f) {
    DrawCommand cmd;
    cmd.op = DrawOp::SetTransform;
    cmd.a = a;
    cmd.b = b;
    cmd.c = c;
    cmd.d = d;
    cmd.e = e;
    cmd.f = f;
    commands_.push_back(std::move(cmd));
}

void DrawList::reset_transform() {
    DrawCommand cmd;
    cmd.op = DrawOp::ResetTransform;
    commands_.push_back(std::move(cmd));
}

void DrawList::fill_text(float x, float y, const std::string& text, float font_size) {
    DrawCommand cmd;
    cmd.op = DrawOp::FillText;
    cmd.a = x;
    cmd.b = y;
    cmd.fill = fill_style_;
    cmd.text = text;
    cmd.font_size = font_size;
    cmd.text_align = text_align_;
    cmd.text_baseline = text_baseline_;
    commands_.push_back(std::move(cmd));
}

void DrawList::stroke_text(float x, float y, const std::string& text, float font_size) {
    DrawCommand cmd;
    cmd.op = DrawOp::StrokeText;
    cmd.a = x;
    cmd.b = y;
    cmd.stroke = stroke_style_;
    cmd.text = text;
    cmd.font_size = font_size;
    cmd.text_align = text_align_;
    cmd.text_baseline = text_baseline_;
    commands_.push_back(std::move(cmd));
}

void DrawList::draw_image(uint64_t image_id, float sx, float sy, float sw, float sh,
                          float dx, float dy, float dw, float dh, bool smooth) {
    DrawCommand cmd;
    cmd.op = DrawOp::DrawImage;
    cmd.image_id = image_id;
    cmd.a = sx;
    cmd.b = sy;
    cmd.c = sw;
    cmd.d = sh;
    cmd.x = dx;
    cmd.y = dy;
    cmd.e = dw;
    cmd.f = dh;
    cmd.flag = smooth;
    commands_.push_back(std::move(cmd));
}

void DrawList::execute(NVGcontext* vg, ImageStore* images, int font_face,
                       float fb_width, float fb_height, float pixel_ratio) const {
    if (!vg) {
        return;
    }

    nvgBeginFrame(vg, fb_width, fb_height, pixel_ratio);
    nvgGlobalAlpha(vg, frame_start_alpha_);

    for (const DrawCommand& cmd : commands_) {
        switch (cmd.op) {
        case DrawOp::ClearRect:
            nvgBeginPath(vg);
            nvgRect(vg, cmd.a, cmd.b, cmd.c, cmd.d);
            nvgFillColor(vg, nvgRGBA(0, 0, 0, 255));
            nvgFill(vg);
            break;
        case DrawOp::FillRect:
            nvgBeginPath(vg);
            nvgRect(vg, cmd.a, cmd.b, cmd.c, cmd.d);
            nvgFillColor(vg, to_nvg(cmd.fill));
            nvgFill(vg);
            break;
        case DrawOp::StrokeRect:
            nvgBeginPath(vg);
            nvgRect(vg, cmd.a, cmd.b, cmd.c, cmd.d);
            nvgStrokeColor(vg, to_nvg(cmd.stroke));
            nvgStrokeWidth(vg, cmd.line_width);
            nvgStroke(vg);
            break;
        case DrawOp::BeginPath:
            nvgBeginPath(vg);
            break;
        case DrawOp::MoveTo:
            nvgMoveTo(vg, cmd.a, cmd.b);
            break;
        case DrawOp::LineTo:
            nvgLineTo(vg, cmd.a, cmd.b);
            break;
        case DrawOp::Arc:
            nvgArc(vg, cmd.a, cmd.b, cmd.c, cmd.d, cmd.e, cmd.flag ? NVG_CCW : NVG_CW);
            break;
        case DrawOp::QuadTo:
            nvgQuadTo(vg, cmd.a, cmd.b, cmd.c, cmd.d);
            break;
        case DrawOp::BezierTo:
            nvgBezierTo(vg, cmd.a, cmd.b, cmd.c, cmd.d, cmd.e, cmd.f);
            break;
        case DrawOp::Rect:
            nvgRect(vg, cmd.a, cmd.b, cmd.c, cmd.d);
            break;
        case DrawOp::ClosePath:
            nvgClosePath(vg);
            break;
        case DrawOp::Fill:
            nvgFillColor(vg, to_nvg(cmd.fill));
            nvgFill(vg);
            break;
        case DrawOp::Stroke:
            nvgStrokeColor(vg, to_nvg(cmd.stroke));
            nvgStrokeWidth(vg, cmd.line_width);
            nvgStroke(vg);
            break;
        case DrawOp::Save:
            nvgSave(vg);
            break;
        case DrawOp::Restore:
            nvgRestore(vg);
            break;
        case DrawOp::Translate:
            nvgTranslate(vg, cmd.a, cmd.b);
            break;
        case DrawOp::Rotate:
            nvgRotate(vg, cmd.a);
            break;
        case DrawOp::Scale:
            nvgScale(vg, cmd.a, cmd.b);
            break;
        case DrawOp::SetTransform:
            nvgResetTransform(vg);
            nvgTransform(vg, cmd.a, cmd.b, cmd.c, cmd.d, cmd.e, cmd.f);
            break;
        case DrawOp::ResetTransform:
            nvgResetTransform(vg);
            break;
        case DrawOp::GlobalAlpha:
            nvgGlobalAlpha(vg, cmd.global_alpha);
            break;
        case DrawOp::FillText:
            if (font_face >= 0 && !cmd.text.empty()) {
                nvgFontFaceId(vg, font_face);
                nvgFontSize(vg, cmd.font_size);
                nvgTextAlign(vg, to_nvg_align(cmd.text_align, cmd.text_baseline));
                nvgFillColor(vg, to_nvg(cmd.fill));
                nvgText(vg, cmd.a, cmd.b, cmd.text.c_str(), nullptr);
            }
            break;
        case DrawOp::StrokeText:
            if (font_face >= 0 && !cmd.text.empty()) {
                nvgFontFaceId(vg, font_face);
                nvgFontSize(vg, cmd.font_size);
                nvgTextAlign(vg, to_nvg_align(cmd.text_align, cmd.text_baseline));
                nvgFillColor(vg, to_nvg(cmd.stroke));
                nvgText(vg, cmd.a, cmd.b, cmd.text.c_str(), nullptr);
            }
            break;
        case DrawOp::DrawImage: {
            const int handle = images ? images->get_or_create_nvg_handle(cmd.image_id, vg, cmd.flag) : 0;
            if (handle > 0 && cmd.c > 0.0f && cmd.d > 0.0f && cmd.e > 0.0f && cmd.f > 0.0f) {
                int iw = 0;
                int ih = 0;
                nvgImageSize(vg, handle, &iw, &ih);
                if (iw > 0 && ih > 0) {
                    const float sx_scale = cmd.e / cmd.c;
                    const float sy_scale = cmd.f / cmd.d;
                    const float ox = cmd.x - cmd.a * sx_scale;
                    const float oy = cmd.y - cmd.b * sy_scale;
                    NVGpaint paint = nvgImagePattern(vg, ox, oy, static_cast<float>(iw) * sx_scale,
                        static_cast<float>(ih) * sy_scale, 0.0f, handle, 1.0f);
                    nvgBeginPath(vg);
                    nvgRect(vg, cmd.x, cmd.y, cmd.e, cmd.f);
                    nvgFillPaint(vg, paint);
                    nvgFill(vg);
                }
            }
            break;
        }
        default:
            break;
        }
    }

    nvgEndFrame(vg);
}

} // namespace qianjs::gfx
