#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace qianjs::cli {

int build_command(const std::filesystem::path& input_path);
int embed_command(const std::filesystem::path& qbc_path);
int run_command(const std::filesystem::path& input_path, std::vector<std::string> script_argv);
int run_bundled_command(int argc, char* argv[]);

} // namespace qianjs::cli
