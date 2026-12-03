#pragma once

#include <qjs/engine.h>

namespace qianjs::modules {

/** Installs module resolver (including embedded 'kontra') and all built-in plugins + web globals. */
void install_builtins(qjs::Engine& engine);

} // namespace qianjs::modules
