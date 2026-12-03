#pragma once

#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace qianjs {

/**
 * Bytecode embedding helper.
 * Format: [executable] [bytecode] [16-byte Footer: "QIANJSBC" + uint32 size + uint32 reserved]
 */
class Embed {
public:
    static constexpr char MAGIC[8] = {'Q', 'I', 'A', 'N', 'J', 'S', 'B', 'C'};
    static constexpr size_t FOOTER_SIZE = 16;

    struct Footer {
        char magic[8];
        uint32_t bytecodeSize;
        uint32_t reserved;
    };

    static std::filesystem::path getExecutablePath() {
#ifdef _WIN32
        char path[MAX_PATH];
        GetModuleFileNameA(NULL, path, MAX_PATH);
        return std::filesystem::path(path);
#elif defined(__APPLE__)
        char path[1024];
        uint32_t size = sizeof(path);
        if (_NSGetExecutablePath(path, &size) == 0) {
            return std::filesystem::canonical(path);
        }
        return std::filesystem::path();
#else
        return std::filesystem::canonical("/proc/self/exe");
#endif
    }

    static std::vector<uint8_t> readBinaryFile(const std::filesystem::path& path) {
        std::ifstream f(path, std::ios::binary | std::ios::ate);
        if (!f) return {};
        auto size = f.tellg();
        f.seekg(0);
        std::vector<uint8_t> data(static_cast<size_t>(size));
        f.read(reinterpret_cast<char*>(data.data()), size);
        return data;
    }

    static bool writeBinaryFile(const std::filesystem::path& path, const std::vector<uint8_t>& data) {
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path());
        }
        std::ofstream f(path, std::ios::binary);
        if (!f) return false;
        f.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
        return f.good();
    }

    static std::string readTextFile(const std::filesystem::path& path) {
        std::ifstream f(path);
        if (!f) return "";
        return std::string(std::istreambuf_iterator<char>(f), {});
    }

    static bool hasEmbeddedBytecode() {
        return !readEmbeddedBytecode().empty();
    }

    static std::vector<uint8_t> readEmbeddedBytecode() {
        std::filesystem::path exePath = getExecutablePath();
        std::ifstream f(exePath, std::ios::binary | std::ios::ate);
        if (!f) return {};

        auto fileSize = static_cast<size_t>(f.tellg());
        if (fileSize < FOOTER_SIZE) return {};

        f.seekg(-static_cast<std::streamoff>(FOOTER_SIZE), std::ios::end);
        Footer footer{};
        f.read(reinterpret_cast<char*>(&footer), sizeof(footer));

        if (std::memcmp(footer.magic, MAGIC, 8) != 0) return {};
        if (footer.bytecodeSize == 0 || footer.bytecodeSize > fileSize - FOOTER_SIZE) return {};

        f.seekg(-static_cast<std::streamoff>(FOOTER_SIZE + footer.bytecodeSize), std::ios::end);
        std::vector<uint8_t> bytecode(footer.bytecodeSize);
        f.read(reinterpret_cast<char*>(bytecode.data()), footer.bytecodeSize);
        return bytecode;
    }

    static std::vector<uint8_t> getCleanExecutable() {
        std::filesystem::path exePath = getExecutablePath();
        std::vector<uint8_t> exeData = readBinaryFile(exePath);
        if (exeData.empty()) return {};

        if (exeData.size() >= FOOTER_SIZE) {
            auto* existingFooter = reinterpret_cast<Footer*>(exeData.data() + exeData.size() - FOOTER_SIZE);
            if (std::memcmp(existingFooter->magic, MAGIC, 8) == 0) {
                size_t originalSize = exeData.size() - FOOTER_SIZE - existingFooter->bytecodeSize;
                exeData.resize(originalSize);
            }
        }
        return exeData;
    }

    static bool createEmbeddedExecutable(const std::vector<uint8_t>& bytecode,
                                         const std::filesystem::path& outputPath) {
        std::vector<uint8_t> exeData = getCleanExecutable();
        if (exeData.empty()) return false;

        std::vector<uint8_t> outputData;
        outputData.reserve(exeData.size() + bytecode.size() + FOOTER_SIZE);
        outputData.insert(outputData.end(), exeData.begin(), exeData.end());
        outputData.insert(outputData.end(), bytecode.begin(), bytecode.end());

        Footer footer{};
        std::memcpy(footer.magic, MAGIC, 8);
        footer.bytecodeSize = static_cast<uint32_t>(bytecode.size());
        footer.reserved = 0;

        const auto* footerBytes = reinterpret_cast<const uint8_t*>(&footer);
        outputData.insert(outputData.end(), footerBytes, footerBytes + sizeof(footer));

        if (!writeBinaryFile(outputPath, outputData)) return false;

#ifndef _WIN32
        std::filesystem::permissions(outputPath,
            std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec,
            std::filesystem::perm_options::add);
#endif
        return true;
    }
};

} // namespace qianjs

using qianjs::Embed;
