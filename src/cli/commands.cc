#include "cli/commands.h"

#include "cli/app.h"
#include "core/embed.h"
#include "modules/builtins.h"

#include <qjs/engine.h>

#include <iostream>

namespace fs = std::filesystem;

namespace qianjs::cli {

int build_command(const fs::path& input_path) {
    if (!fs::exists(input_path)) {
        std::cerr << "Error: File not found: " << input_path << std::endl;
        return 1;
    }

    std::string code = Embed::readTextFile(input_path);
    if (code.empty()) {
        std::cerr << "Error: Cannot read file: " << input_path << std::endl;
        return 1;
    }

    qjs::Engine engine;
    modules::install_builtins(engine);
    qjs::CompileResult result = engine.compileModule(code, input_path.string());
    if (!result.success) {
        std::cerr << "Compile error: " << result.error.message << std::endl;
        return 1;
    }

    fs::path output_path = fs::path("dist") / input_path.stem();
    output_path.replace_extension(".qbc");

    if (!Embed::writeBinaryFile(output_path, result.value)) {
        std::cerr << "Error: Cannot write file: " << output_path << std::endl;
        return 1;
    }

    std::cout << "Compiled: " << input_path.string() << " -> " << output_path.string() << " ("
              << result.value.size() << " bytes)" << std::endl;
    return 0;
}

int embed_command(const fs::path& qbc_path) {
    if (!fs::exists(qbc_path)) {
        std::cerr << "Error: File not found: " << qbc_path << std::endl;
        return 1;
    }

    if (qbc_path.extension() != ".qbc") {
        std::cerr << "Error: Expected .qbc file, got: " << qbc_path << std::endl;
        return 1;
    }

    std::vector<uint8_t> bytecode = Embed::readBinaryFile(qbc_path);
    if (bytecode.empty()) {
        std::cerr << "Error: Cannot read bytecode file: " << qbc_path << std::endl;
        return 1;
    }

    fs::path output_path = qbc_path.parent_path() / qbc_path.stem();
#ifdef _WIN32
    output_path.replace_extension(".exe");
#endif

    if (!Embed::createEmbeddedExecutable(bytecode, output_path)) {
        std::cerr << "Error: Cannot create embedded executable: " << output_path << std::endl;
        return 1;
    }

    const auto output_size = fs::file_size(output_path);
    std::cout << "Embedded: " << qbc_path.string() << " -> " << output_path.string() << " (" << output_size
              << " bytes)" << std::endl;
    return 0;
}

int run_command(const fs::path& input_path, std::vector<std::string> script_argv) {
    if (!fs::exists(input_path)) {
        std::cerr << "Error: File not found: " << input_path << std::endl;
        return 1;
    }
    if (script_argv.empty()) {
        script_argv.push_back(input_path.string());
    }
    return Application::run_script(input_path, std::move(script_argv));
}

int run_bundled_command(int argc, char* argv[]) {
    std::vector<std::string> script_argv;
    script_argv.reserve(static_cast<size_t>(argc));
    for (int i = 0; i < argc; ++i) {
        script_argv.emplace_back(argv[i]);
    }

    const int embedded = Application::run_embedded(std::move(script_argv));
    if (embedded >= 0) {
        return embedded;
    }

    const fs::path exe_path = Embed::getExecutablePath();
    const fs::path exe_dir = exe_path.parent_path();
    const std::string exe_name = exe_path.stem().string();

    fs::path qbc_path = exe_dir / (exe_name + ".qbc");
    if (fs::exists(qbc_path)) {
        return run_command(qbc_path, {qbc_path.string()});
    }

    qbc_path = fs::path(exe_name + ".qbc");
    if (fs::exists(qbc_path)) {
        return run_command(qbc_path, {qbc_path.string()});
    }

    return -1;
}

} // namespace qianjs::cli
