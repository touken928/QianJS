#include "modules/builtins.h"

#include "modules/canvas.h"
#include "modules/console.h"
#include "modules/fs.h"
#include "modules/process.h"
#include "modules/timers.h"
#include "modules/web.h"

#include <qjs/resolver.h>

#include <memory>
#include <optional>
#include <string>

const char* qianjs_kontra_source();

namespace qianjs::modules {

namespace {

class BuiltinModuleResolver : public qjs::IModuleResolver {
public:
    std::optional<std::string> load(const std::string& name) override {
        if (name == "kontra" || name == "kontra.mjs") {
            return std::string(qianjs_kontra_source());
        }
        return fallback_.load(name);
    }

private:
    qjs::FileModuleResolver fallback_;
};

} // namespace

void install_builtins(qjs::Engine& engine) {
    engine.setModuleResolver(std::make_shared<BuiltinModuleResolver>());
    engine.install<ConsolePlugin>();
    engine.install<ProcessPlugin>();
    engine.install<TimersPlugin>();
    engine.install<FsPlugin>();
    engine.install<CanvasPlugin>();
    engine.install<WebPlugin>();
    (void)install_web_globals(engine);
}

} // namespace qianjs::modules
