#pragma once

#include <qjs/engine.h>
#include <qjs/value.h>

#include <cstdint>
#include <string>

struct FsStatInfo {
    int64_t dev = 0;
    int64_t ino = 0;
    int64_t mode = 0;
    int64_t nlink = 0;
    int64_t uid = 0;
    int64_t gid = 0;
    int64_t rdev = 0;
    int64_t size = 0;
    int64_t blksize = 0;
    int64_t blocks = 0;
    double atime_ms = 0.0;
    double mtime_ms = 0.0;
    double ctime_ms = 0.0;
    double birthtime_ms = 0.0;
    bool is_file = false;
    bool is_dir = false;
    bool is_symlink = false;
    bool is_chr = false;
    bool is_blk = false;
    bool is_fifo = false;
    bool is_sock = false;
};

bool fs_stat_path(const std::string& path, FsStatInfo& out, std::string& err);

/** Plain object shaped like Node `fs.Stats` (fields only, no methods). */
qjs::Value fs_stat_to_value(qjs::Engine& engine, const FsStatInfo& st);
