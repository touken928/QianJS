#include "modules/canvas.h"

#include "core/instance.h"
#include "gfx/events.h"
#include "gfx/image.h"
#include "gfx/window.h"
#include "modules/canvas_color.h"

#include <qjs/engine.h>
#include <qjs/module.h>
#include <qjs/object.h>
#include <qjs/value.h>

#include <SDL3/SDL.h>

#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace {

using qianjs::canvas::parse_color;

qianjs::gfx::PlatformCanvas* canvas_by_id(uint64_t id) {
    qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
    return inst ? inst->canvases().get(id) : nullptr;
}

qjs::Value build_2d_context(qjs::Engine& engine, uint64_t canvas_id) {
    qjs::ObjectBuilder b(engine);
    b.set("_canvasId", static_cast<int64_t>(canvas_id));

    b.accessor(
        "fillStyle",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.string(c->fill_style_css());
            }
            return engine.undefined();
        },
        [&engine, canvas_id](qjs::Value arg) {
            qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id);
            if (!c) return;
            auto col = parse_color(arg);
            if (!col.success) {
                (void)engine.throwTypeError(col.error.message);
                return;
            }
            auto s = arg.toString();
            c->set_fill_style(col.value, s.success ? std::move(s.value) : std::string{});
        });

    b.accessor(
        "strokeStyle",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.string(c->stroke_style_css());
            }
            return engine.undefined();
        },
        [&engine, canvas_id](qjs::Value arg) {
            qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id);
            if (!c) return;
            auto col = parse_color(arg);
            if (!col.success) {
                (void)engine.throwTypeError(col.error.message);
                return;
            }
            auto s = arg.toString();
            c->set_stroke_style(col.value, s.success ? std::move(s.value) : std::string{});
        });

    b.accessor(
        "lineWidth",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.float64(c->line_width());
            }
            return engine.undefined();
        },
        [canvas_id](qjs::Value arg) {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                if (auto n = arg.toFloat64(); n.success && n.value > 0.0) {
                    c->set_line_width(static_cast<float>(n.value));
                }
            }
        });

    b.accessor(
        "font",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.string(c->font_css());
            }
            return engine.undefined();
        },
        [canvas_id](qjs::Value arg) {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                if (auto s = arg.toString(); s.success) {
                    c->set_font_css(s.value);
                }
            }
        });

    b.accessor(
        "globalAlpha",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.float64(c->global_alpha());
            }
            return engine.undefined();
        },
        [canvas_id](qjs::Value arg) {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                if (auto n = arg.toFloat64(); n.success) {
                    c->set_global_alpha(static_cast<float>(n.value));
                }
            }
        });

    b.accessor(
        "textAlign",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.string(c->text_align());
            }
            return engine.undefined();
        },
        [canvas_id](qjs::Value arg) {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                if (auto s = arg.toString(); s.success) {
                    c->set_text_align(s.value);
                }
            }
        });

    b.accessor(
        "textBaseline",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.string(c->text_baseline());
            }
            return engine.undefined();
        },
        [canvas_id](qjs::Value arg) {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                if (auto s = arg.toString(); s.success) {
                    c->set_text_baseline(s.value);
                }
            }
        });

    b.accessor(
        "imageSmoothingEnabled",
        [&engine, canvas_id]() -> qjs::Value {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                return engine.boolValue(c->image_smoothing_enabled());
            }
            return engine.boolValue(true);
        },
        [canvas_id](qjs::Value arg) {
            if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                if (auto b0 = arg.toBool(); b0.success) {
                    c->set_image_smoothing_enabled(b0.value);
                }
            }
        });

    b.func("clearRect", std::function<void(double, double, double, double)>([canvas_id](double x, double y, double w, double h) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().clear_rect(static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(w), static_cast<float>(h));
            c->mark_dirty();
        }
    }));
    b.func("fillRect", std::function<void(double, double, double, double)>([canvas_id](double x, double y, double w, double h) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().fill_rect(static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(w), static_cast<float>(h));
            c->mark_dirty();
        }
    }));
    b.func("strokeRect", std::function<void(double, double, double, double)>([canvas_id](double x, double y, double w, double h) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().stroke_rect(static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(w), static_cast<float>(h));
            c->mark_dirty();
        }
    }));

    b.func("beginPath", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().begin_path();
        }
    }));
    b.func("moveTo", std::function<void(double, double)>([canvas_id](double x, double y) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().move_to(static_cast<float>(x), static_cast<float>(y));
        }
    }));
    b.func("lineTo", std::function<void(double, double)>([canvas_id](double x, double y) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().line_to(static_cast<float>(x), static_cast<float>(y));
        }
    }));
    b.func("rect", std::function<void(double, double, double, double)>([canvas_id](double x, double y, double w, double h) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().rect(static_cast<float>(x), static_cast<float>(y),
                static_cast<float>(w), static_cast<float>(h));
        }
    }));
    b.func("arc", std::function<void(std::vector<qjs::Value>)>([&engine, canvas_id](std::vector<qjs::Value> args) {
        if (args.size() < 5 || args.size() > 6) {
            (void)engine.throwTypeError("arc: expected 5 or 6 arguments");
            return;
        }
        auto cx = args[0].toFloat64();
        auto cy = args[1].toFloat64();
        auto r = args[2].toFloat64();
        auto a0 = args[3].toFloat64();
        auto a1 = args[4].toFloat64();
        if (!cx.success || !cy.success || !r.success || !a0.success || !a1.success) {
            (void)engine.throwTypeError("arc: numeric arguments required");
            return;
        }
        bool ccw = false;
        if (args.size() == 6) {
            if (auto flag = args[5].toBool(); flag.success) {
                ccw = flag.value;
            }
        }
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().arc(static_cast<float>(cx.value), static_cast<float>(cy.value),
                static_cast<float>(r.value), static_cast<float>(a0.value), static_cast<float>(a1.value), ccw);
        }
    }));
    b.func("quadraticCurveTo",
        std::function<void(double, double, double, double)>([canvas_id](double cpx, double cpy, double x, double y) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().quadratic_curve_to(static_cast<float>(cpx), static_cast<float>(cpy),
                static_cast<float>(x), static_cast<float>(y));
        }
    }));
    b.func("bezierCurveTo",
        std::function<void(double, double, double, double, double, double)>(
            [canvas_id](double cp1x, double cp1y, double cp2x, double cp2y, double x, double y) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().bezier_curve_to(static_cast<float>(cp1x), static_cast<float>(cp1y),
                static_cast<float>(cp2x), static_cast<float>(cp2y), static_cast<float>(x), static_cast<float>(y));
        }
    }));
    b.func("closePath", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().close_path();
        }
    }));
    b.func("fill", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().fill();
            c->mark_dirty();
        }
    }));
    b.func("stroke", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().stroke();
            c->mark_dirty();
        }
    }));

    b.func("save", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().save();
        }
    }));
    b.func("restore", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().restore();
        }
    }));
    b.func("translate", std::function<void(double, double)>([canvas_id](double x, double y) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().translate(static_cast<float>(x), static_cast<float>(y));
        }
    }));
    b.func("rotate", std::function<void(double)>([canvas_id](double a) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().rotate(static_cast<float>(a));
        }
    }));
    b.func("scale", std::function<void(double, double)>([canvas_id](double sx, double sy) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().scale(static_cast<float>(sx), static_cast<float>(sy));
        }
    }));
    b.func("setTransform",
        std::function<void(double, double, double, double, double, double)>(
            [canvas_id](double a, double b0, double c0, double d, double e, double f) {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().set_transform(static_cast<float>(a), static_cast<float>(b0), static_cast<float>(c0),
                static_cast<float>(d), static_cast<float>(e), static_cast<float>(f));
        }
    }));
    b.func("resetTransform", std::function<void()>([canvas_id]() {
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().reset_transform();
        }
    }));

    auto draw_text_fn = [&engine, canvas_id](const char* op_name, bool stroke) {
        return std::function<void(std::vector<qjs::Value>)>(
            [&engine, canvas_id, op_name, stroke](std::vector<qjs::Value> args) {
                if (args.size() < 3 || args.size() > 4) {
                    (void)engine.throwTypeError(std::string(op_name) + ": expected 3 or 4 arguments");
                    return;
                }
                auto text = args[0].toString();
                auto x = args[1].toFloat64();
                auto y = args[2].toFloat64();
                if (!text.success || !x.success || !y.success) {
                    (void)engine.throwTypeError(std::string(op_name) + ": invalid arguments");
                    return;
                }
                if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
                    if (stroke) {
                        c->draw_list().stroke_text(static_cast<float>(x.value), static_cast<float>(y.value),
                            text.value, c->font_size());
                    } else {
                        c->draw_list().fill_text(static_cast<float>(x.value), static_cast<float>(y.value),
                            text.value, c->font_size());
                    }
                    c->mark_dirty();
                }
            });
    };
    b.func("fillText", draw_text_fn("fillText", false));
    b.func("strokeText", draw_text_fn("strokeText", true));
    b.func("measureText", std::function<qjs::Value(std::string)>([&engine, canvas_id](std::string text) -> qjs::Value {
        float font = 16.f;
        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            font = c->font_size();
        }
        const float est = static_cast<float>(text.size()) * font * 0.55f;
        return engine.object().set("width", est).build();
    }));

    b.func("drawImage", std::function<void(std::vector<qjs::Value>)>([&engine, canvas_id](std::vector<qjs::Value> args) {
        if (args.size() != 3 && args.size() != 5 && args.size() != 9) {
            (void)engine.throwTypeError("drawImage: expected 3, 5, or 9 arguments");
            return;
        }
        if (!args[0].isObject()) {
            return;
        }
        auto id_prop = args[0].getProperty("_imageId");
        if (!id_prop.success || id_prop.value.isUndefined() || id_prop.value.isNull()) {
            return;
        }
        auto id_val = id_prop.value.toInt64();
        if (!id_val.success || id_val.value <= 0) {
            return;
        }
        qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
        if (!inst) {
            return;
        }
        const qianjs::gfx::ImageData* img = inst->images().get(static_cast<uint64_t>(id_val.value));
        if (!img || img->width <= 0 || img->height <= 0) {
            return;
        }

        double sx = 0.0;
        double sy = 0.0;
        double sw = static_cast<double>(img->width);
        double sh = static_cast<double>(img->height);
        double dx = 0.0;
        double dy = 0.0;
        double dw = sw;
        double dh = sh;

        if (args.size() == 3) {
            auto x = args[1].toFloat64();
            auto y = args[2].toFloat64();
            if (!x.success || !y.success) return;
            dx = x.value;
            dy = y.value;
        } else if (args.size() == 5) {
            auto x = args[1].toFloat64();
            auto y = args[2].toFloat64();
            auto w = args[3].toFloat64();
            auto h = args[4].toFloat64();
            if (!x.success || !y.success || !w.success || !h.success) return;
            dx = x.value;
            dy = y.value;
            dw = w.value;
            dh = h.value;
        } else {
            auto sxr = args[1].toFloat64();
            auto syr = args[2].toFloat64();
            auto swr = args[3].toFloat64();
            auto shr = args[4].toFloat64();
            auto dxr = args[5].toFloat64();
            auto dyr = args[6].toFloat64();
            auto dwr = args[7].toFloat64();
            auto dhr = args[8].toFloat64();
            if (!sxr.success || !syr.success || !swr.success || !shr.success ||
                !dxr.success || !dyr.success || !dwr.success || !dhr.success) {
                return;
            }
            sx = sxr.value;
            sy = syr.value;
            sw = swr.value;
            sh = shr.value;
            dx = dxr.value;
            dy = dyr.value;
            dw = dwr.value;
            dh = dhr.value;
        }

        if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(canvas_id)) {
            c->draw_list().draw_image(img->id, static_cast<float>(sx), static_cast<float>(sy),
                static_cast<float>(sw), static_cast<float>(sh), static_cast<float>(dx), static_cast<float>(dy),
                static_cast<float>(dw), static_cast<float>(dh), c->image_smoothing_enabled());
            c->mark_dirty();
        }
    }));

    return b.build();
}

std::string title_from_options(const qjs::Value& opt) {
    if (opt.isObject()) {
        auto ts = opt.getProperty("title");
        if (ts.success && !ts.value.isUndefined()) {
            auto s = ts.value.toString();
            if (s.success) {
                return std::move(s.value);
            }
        }
    } else {
        auto s = opt.toString();
        if (s.success) {
            return std::move(s.value);
        }
    }
    return "QianJS";
}

} // namespace

const char* CanvasPlugin::name() const {
    return "canvas";
}

void CanvasPlugin::install(qjs::Context& ctx, qjs::Module& root) {
    qjs::Engine& eng = ctx.engine();
    auto& m = root.module("canvas");

    m.func("createCanvas",
        std::function<qjs::Value(int, int, std::optional<qjs::Value>)>([&eng](int w, int h,
                                                                              std::optional<qjs::Value> options) -> qjs::Value {
        if (w <= 0 || h <= 0) {
            return eng.throwTypeError("createCanvas: width and height must be positive");
        }
        std::string title = "QianJS";
        if (options) {
            title = title_from_options(*options);
        }

        qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
        if (!inst) {
            return eng.throwTypeError("createCanvas: no active runtime instance");
        }
        const uint64_t id = inst->canvases().create(w, h, title);
        if (id == 0) {
            return eng.throwTypeError("createCanvas: failed to create window");
        }

        return eng.object()
            .accessor(
                "width",
                [&eng, id]() -> qjs::Value {
                    if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(id)) {
                        return eng.int64(c->width());
                    }
                    return eng.int64(0);
                },
                [id](qjs::Value v) {
                    if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(id)) {
                        if (auto n = v.toInt32(); n.success && n.value > 0) {
                            c->resize(n.value, c->height());
                        }
                    }
                })
            .accessor(
                "height",
                [&eng, id]() -> qjs::Value {
                    if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(id)) {
                        return eng.int64(c->height());
                    }
                    return eng.int64(0);
                },
                [id](qjs::Value v) {
                    if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(id)) {
                        if (auto n = v.toInt32(); n.success && n.value > 0) {
                            c->resize(c->width(), n.value);
                        }
                    }
                })
            .set("_canvasId", static_cast<int64_t>(id))
            .func("getContext", std::function<qjs::Value(std::string)>([&eng, id](std::string type) -> qjs::Value {
                if (type != "2d") {
                    return eng.undefined();
                }
                return build_2d_context(eng, id);
            }))
            .func("onEvent", std::function<void(qjs::Value)>([id](qjs::Value fn) {
                if (qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current()) {
                    inst->canvases().set_event_handler(id, std::move(fn));
                }
            }))
            .func("present", std::function<void()>([id]() {
                if (qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current()) {
                    if (qianjs::gfx::PlatformCanvas* c = inst->canvases().get(id)) {
                        c->present(&inst->images());
                    }
                }
            }))
            .func("pollEvents", std::function<qjs::Value()>([&eng, id]() -> qjs::Value {
                qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
                if (!inst) {
                    return eng.throwTypeError("pollEvents: no active runtime instance");
                }
                qianjs::gfx::PlatformCanvas* canvas = canvas_by_id(id);
                if (!canvas || !canvas->inited()) {
                    return eng.throwTypeError("pollEvents: invalid canvas");
                }
                std::vector<SDL_Event> batch = inst->canvases().take_events(id);
                return eng.object()
                    .set("events", qianjs::gfx::events_to_value(eng, batch, canvas->sdl_window_id()))
                    .build();
            }))
            .func("isKeyDown", std::function<qjs::Value(qjs::Value)>([&eng, id](qjs::Value key_arg) -> qjs::Value {
                if (qianjs::gfx::PlatformCanvas* c = canvas_by_id(id)) {
                    return c->is_key_down_js(eng, key_arg);
                }
                return eng.boolValue(false);
            }))
            .func("close", std::function<void()>([id]() {
                if (qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current()) {
                    inst->canvases().destroy(id);
                }
            }))
            .build();
    }));

    m.func("decodeImage", std::function<qjs::Value(qjs::Value)>([&eng](qjs::Value data) -> qjs::Value {
        auto bytes = data.toBytes();
        if (!bytes.success) {
            return eng.throwTypeError("decodeImage: expected ArrayBuffer or TypedArray");
        }
        qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
        if (!inst) {
            return eng.throwTypeError("decodeImage: no active runtime instance");
        }
        int w = 0;
        int h = 0;
        const uint64_t id = inst->images().decode(bytes.value.data(), bytes.value.size(), w, h);
        if (id == 0) {
            return eng.throwTypeError("decodeImage: failed to decode image");
        }
        return eng.object()
            .set("id", static_cast<int64_t>(id))
            .set("width", static_cast<int64_t>(w))
            .set("height", static_cast<int64_t>(h))
            .build();
    }));

    m.func("pumpEvents", std::function<qjs::Value()>([&eng]() -> qjs::Value {
        qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
        if (!inst) {
            return eng.throwTypeError("pumpEvents: no active runtime instance");
        }
        inst->canvases().pump_and_dispatch(eng);
        return eng.object().set("quit", inst->canvases().quit_requested()).build();
    }));
}
