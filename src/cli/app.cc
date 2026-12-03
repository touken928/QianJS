#include "cli/app.h"

#include "core/context.h"
#include "core/embed.h"
#include "core/instance.h"

#include <chrono>
#include <iostream>
#include <utility>

namespace qianjs {

int Application::run_script(const std::filesystem::path& input_path, std::vector<std::string> argv) {
    RuntimeInstance instance;
    instance.initialize();

    if (argv.empty()) {
        instance.host().argv.push_back(input_path.string());
    } else {
        instance.host().argv = std::move(argv);
    }
    instance.host().env = captureEnvironment();

    bool ok = false;
    if (input_path.extension() == ".qbc") {
        std::vector<uint8_t> bytecode = Embed::readBinaryFile(input_path);
        if (bytecode.empty()) {
            std::cerr << "Error: Cannot read bytecode: " << input_path << std::endl;
            instance.shutdown();
            return 1;
        }
        ok = instance.run_bytecode(bytecode.data(), bytecode.size());
    } else {
        ok = instance.run_file(input_path);
    }

    if (!ok) {
        instance.shutdown();
        return 1;
    }

    instance.run_until_idle(std::chrono::hours(24));
    const int code = instance.host().exit_code;
    instance.shutdown();
    return code;
}

int Application::run_embedded(std::vector<std::string> argv) {
    std::vector<uint8_t> embedded = Embed::readEmbeddedBytecode();
    if (embedded.empty()) {
        return -1;
    }

    RuntimeInstance instance;
    instance.initialize();
    instance.host().argv = std::move(argv);
    instance.host().env = captureEnvironment();

    if (!instance.run_bytecode(embedded.data(), embedded.size())) {
        instance.shutdown();
        return 1;
    }

    instance.run_until_idle(std::chrono::hours(24));
    const int code = instance.host().exit_code;
    instance.shutdown();
    return code;
}

} // namespace qianjs
