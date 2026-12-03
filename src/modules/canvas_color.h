#pragma once

#include "gfx/draw_list.h"

#include <qjs/result.h>
#include <qjs/value.h>

#include <string>

namespace qianjs::canvas {

qjs::Result<gfx::Color4> parse_color(const qjs::Value& v);
qjs::Result<gfx::Color4> parse_color_string(std::string s);

} // namespace qianjs::canvas
