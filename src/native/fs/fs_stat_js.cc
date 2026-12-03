#include "native/fs/fs_stat_js.h"

#include <qjs/object.h>

#include <cerrno>
#include <cstring>

#include <sys/stat.h>

namespace {

#if !defined(_WIN32)
double timespec_to_ms(const struct timespec& t) {
    return static_cast<double>(t.tv_sec) * 1000.0 + static_cast<double>(t.tv_nsec) / 1000000.0;
}
#endif

} // namespace

bool fs_stat_path(const std::string& path, FsStatInfo& out, std::string& err) {
#ifdef _WIN32
    struct _stat64 st {};
    if (_stat64(path.c_str(), &st) != 0) {
        err = std::strerror(errno);
        return false;
    }
    out.dev = static_cast<int64_t>(st.st_dev);
    out.ino = static_cast<int64_t>(st.st_ino);
    out.mode = static_cast<int64_t>(st.st_mode);
    out.nlink = static_cast<int64_t>(st.st_nlink);
    out.uid = static_cast<int64_t>(st.st_uid);
    out.gid = static_cast<int64_t>(st.st_gid);
    out.rdev = static_cast<int64_t>(st.st_rdev);
    out.size = static_cast<int64_t>(st.st_size);
    out.blksize = 4096;
    out.blocks = (st.st_size + 511) / 512;
    out.atime_ms = static_cast<double>(st.st_atime) * 1000.0;
    out.mtime_ms = static_cast<double>(st.st_mtime) * 1000.0;
    out.ctime_ms = static_cast<double>(st.st_ctime) * 1000.0;
    out.birthtime_ms = out.ctime_ms;
    out.is_file = (st.st_mode & _S_IFMT) == _S_IFREG;
    out.is_dir = (st.st_mode & _S_IFMT) == _S_IFDIR;
    out.is_symlink = false;
    out.is_chr = (st.st_mode & _S_IFMT) == _S_IFCHR;
    out.is_blk = false;
    out.is_fifo = false;
    out.is_sock = false;
    return true;
#else
    struct stat st {};
    if (::stat(path.c_str(), &st) != 0) {
        err = std::strerror(errno);
        return false;
    }
    out.dev = static_cast<int64_t>(st.st_dev);
    out.ino = static_cast<int64_t>(st.st_ino);
    out.mode = static_cast<int64_t>(st.st_mode);
    out.nlink = static_cast<int64_t>(st.st_nlink);
    out.uid = static_cast<int64_t>(st.st_uid);
    out.gid = static_cast<int64_t>(st.st_gid);
    out.rdev = static_cast<int64_t>(st.st_rdev);
    out.size = static_cast<int64_t>(st.st_size);
    out.blksize = static_cast<int64_t>(st.st_blksize);
    out.blocks = static_cast<int64_t>(st.st_blocks);
#if defined(__APPLE__)
    out.atime_ms = timespec_to_ms(st.st_atimespec);
    out.mtime_ms = timespec_to_ms(st.st_mtimespec);
    out.ctime_ms = timespec_to_ms(st.st_ctimespec);
    out.birthtime_ms = timespec_to_ms(st.st_birthtimespec);
#else
    out.atime_ms = timespec_to_ms(st.st_atim);
    out.mtime_ms = timespec_to_ms(st.st_mtim);
    out.ctime_ms = timespec_to_ms(st.st_ctim);
    out.birthtime_ms = out.ctime_ms;
#endif
    out.is_file = S_ISREG(st.st_mode);
    out.is_dir = S_ISDIR(st.st_mode);
    out.is_symlink = S_ISLNK(st.st_mode);
    out.is_chr = S_ISCHR(st.st_mode);
    out.is_blk = S_ISBLK(st.st_mode);
    out.is_fifo = S_ISFIFO(st.st_mode);
    out.is_sock = S_ISSOCK(st.st_mode);
    return true;
#endif
}

qjs::Value fs_stat_to_value(qjs::Engine& engine, const FsStatInfo& st) {
    return engine.object()
        .set("dev", st.dev)
        .set("ino", st.ino)
        .set("mode", st.mode)
        .set("nlink", st.nlink)
        .set("uid", st.uid)
        .set("gid", st.gid)
        .set("rdev", st.rdev)
        .set("size", st.size)
        .set("blksize", st.blksize)
        .set("blocks", st.blocks)
        .set("atimeMs", st.atime_ms)
        .set("mtimeMs", st.mtime_ms)
        .set("ctimeMs", st.ctime_ms)
        .set("birthtimeMs", st.birthtime_ms)
        .set("isFile", st.is_file)
        .set("isDirectory", st.is_dir)
        .set("isSymbolicLink", st.is_symlink)
        .set("isCharacterDevice", st.is_chr)
        .set("isBlockDevice", st.is_blk)
        .set("isFIFO", st.is_fifo)
        .set("isSocket", st.is_sock)
        .build();
}
