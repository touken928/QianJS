#pragma once

#include <qjs/engine.h>
#include <qjs/plugin.h>

namespace qianjs::modules {

bool install_web_globals(qjs::Engine& engine);

} // namespace qianjs::modules

class WebPlugin : public qjs::IPlugin {
public:
    const char* name() const override;
    void install(qjs::Context& ctx, qjs::Module& root) override;
};
