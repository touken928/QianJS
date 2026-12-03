#include "modules/fs.h"

#include "core/instance.h"
#include "core/promise.h"
#include "modules/fs_stat.h"

#include <qjs/engine.h>
#include <qjs/module.h>
#include <qjs/object.h>
#include <qjs/value.h>

#include <climits>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;

bool read_file_impl(const fs::path& p, std::string& out, std::string& err) {
    std::error_code ec;
    const fs::file_status st = fs::status(p, ec);
    if (ec) {
        err = ec.message();
        return false;
    }
    if (fs::is_directory(st)) {
        err = "EISDIR: illegal operation on a directory";
        return false;
    }
    const auto sz_u = fs::file_size(p, ec);
    if (ec) {
        err = ec.message();
        return false;
    }
    if (sz_u > static_cast<std::uintmax_t>(SIZE_MAX)) {
        err = "file too large";
        return false;
    }
    const std::size_t sz = static_cast<std::size_t>(sz_u);
    if (sz == 0) {
        out.clear();
        return true;
    }
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        err = "cannot open or read file";
        return false;
    }
    out.resize(sz);
    in.read(out.data(), static_cast<std::streamsize>(sz));
    if (!in || static_cast<std::size_t>(in.gcount()) != sz) {
        out.clear();
        err = "failed to read file";
        return false;
    }
    return true;
}

bool write_file_impl(const std::string& path, const std::vector<uint8_t>& data, std::string& err) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        err = "writeFile: cannot open file for write";
        return false;
    }
    if (!data.empty()) {
        out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
    }
    if (!out) {
        err = "writeFile: write failed";
        return false;
    }
    return true;
}

bool extract_write_bytes(const qjs::Value& data, std::vector<uint8_t>& out, std::string& err) {
    if (auto b = data.toBytes(); b.success) {
        out = std::move(b.value);
        return true;
    }
    if (data.isString()) {
        auto asStr = data.toString();
        if (!asStr.success) {
            err = "writeFile: invalid string data";
            return false;
        }
        out.assign(asStr.value.begin(), asStr.value.end());
        return true;
    }
    err = "writeFile: data must be string, ArrayBuffer, or TypedArray";
    return false;
}

qjs::Value dispatch_fs_io(qjs::Engine& engine, std::function<void()> work,
                          std::function<void(qjs::Engine&, const std::shared_ptr<qjs::Promise>&)> on_complete) {
    auto ph = qianjs::promise::create_shared(engine);
    if (!ph) {
        return {};
    }

    qianjs::RuntimeInstance* inst = qianjs::RuntimeInstance::current();
    const bool posted = inst && inst->scheduler().post_io(std::move(work),
        [ph, on_complete = std::move(on_complete)](qjs::Engine& eng) {
            on_complete(eng, ph);
            qianjs::promise::release(ph.get());
        });

    if (!posted) {
        ph->reject("Runtime shut down", "ESHUTDOWN");
        qianjs::promise::release(ph.get());
    }

    return ph->toValue();
}

qjs::Value fsReadFileAsync(qjs::Engine& engine, std::string path, bool asBuffer) {
    struct Result {
        bool ok = false;
        std::string data;
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), res]() { res->ok = read_file_impl(fs::path(path), res->data, res->err); },
        [res, asBuffer](qjs::Engine&, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else if (asBuffer) {
                ph->resolveBytes(reinterpret_cast<const uint8_t*>(res->data.data()), res->data.size());
            } else {
                ph->resolveString(res->data);
            }
        });
}

qjs::Value fsWriteFileAsync(qjs::Engine& engine, std::string path, std::vector<uint8_t> data) {
    struct Result {
        bool ok = false;
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), data = std::move(data), res]() { res->ok = write_file_impl(path, data, res->err); },
        [res](qjs::Engine&, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else {
                ph->resolveVoid();
            }
        });
}

qjs::Value fsMkdirAsync(qjs::Engine& engine, std::string path, bool recursive) {
    struct Result {
        bool ok = false;
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), recursive, res]() {
            std::error_code ec;
            if (recursive) {
                fs::create_directories(fs::path(path), ec);
                if (ec) {
                    res->err = ec.message();
                    return;
                }
            } else {
                const bool created = fs::create_directory(fs::path(path), ec);
                if (ec) {
                    res->err = ec.message();
                    return;
                }
                if (!created) {
                    res->err = "EEXIST: file already exists, mkdir";
                    return;
                }
            }
            res->ok = true;
        },
        [res](qjs::Engine&, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else {
                ph->resolveVoid();
            }
        });
}

qjs::Value fsReaddirAsync(qjs::Engine& engine, std::string path) {
    struct Result {
        bool ok = false;
        std::vector<std::string> names;
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), res]() {
            const fs::path p(path);
            std::error_code ec;
            const fs::file_status st = fs::status(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (!fs::is_directory(st)) {
                res->err = "ENOTDIR: not a directory";
                return;
            }
            for (const auto& ent : fs::directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
                if (ec) {
                    res->err = ec.message();
                    return;
                }
                res->names.push_back(ent.path().filename().string());
            }
            if (ec) {
                res->err = ec.message();
                return;
            }
            res->ok = true;
        },
        [res](qjs::Engine& eng, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else {
                auto arr = eng.array();
                for (const auto& name : res->names) {
                    arr.push(name);
                }
                ph->resolve(arr.build());
            }
        });
}

qjs::Value fsStatAsync(qjs::Engine& engine, std::string path) {
    struct Result {
        bool ok = false;
        FsStatInfo stat{};
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), res]() { res->ok = fs_stat_path(path, res->stat, res->err); },
        [res](qjs::Engine& eng, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else {
                ph->resolve(fs_stat_to_value(eng, res->stat));
            }
        });
}

qjs::Value fsUnlinkAsync(qjs::Engine& engine, std::string path) {
    struct Result {
        bool ok = false;
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), res]() {
            const fs::path p(path);
            std::error_code ec;
            const auto sl = fs::symlink_status(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (fs::is_directory(sl) && !fs::is_symlink(sl)) {
                res->err = "EISDIR: illegal operation on a directory";
                return;
            }
            const bool removed = fs::remove(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (!removed) {
                res->err = "ENOENT: no such file or directory";
                return;
            }
            res->ok = true;
        },
        [res](qjs::Engine&, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else {
                ph->resolveVoid();
            }
        });
}

qjs::Value fsRmdirAsync(qjs::Engine& engine, std::string path) {
    struct Result {
        bool ok = false;
        std::string err;
    };
    auto res = std::make_shared<Result>();
    return dispatch_fs_io(
        engine,
        [path = std::move(path), res]() {
            const fs::path p(path);
            std::error_code ec;
            const fs::file_status st = fs::status(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (!fs::is_directory(st)) {
                res->err = "ENOTDIR: not a directory";
                return;
            }
            const bool empty = fs::is_empty(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (!empty) {
                res->err = "ENOTEMPTY: directory not empty";
                return;
            }
            const bool removed = fs::remove(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (!removed) {
                res->err = "ENOENT: no such file or directory";
                return;
            }
            res->ok = true;
        },
        [res](qjs::Engine&, const std::shared_ptr<qjs::Promise>& ph) {
            if (!res->ok) {
                ph->reject(res->err);
            } else {
                ph->resolveVoid();
            }
        });
}

qjs::Value fail(qjs::Engine& eng, const std::string& message) {
    return eng.throwTypeError(message);
}

qjs::Value fail_ec(qjs::Engine& eng, const char* prefix, const std::error_code& ec) {
    return fail(eng, std::string(prefix) + ec.message());
}

void install_fs_sync(qjs::Engine& eng, qjs::Module& sync) {
    sync.func("readFile", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        std::string data;
        std::string err;
        if (!read_file_impl(fs::path(pathStr), data, err)) {
            return fail(eng, "readFile: " + err);
        }
        return eng.string(data);
    }));

    sync.func("readFileBytes", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        std::string data;
        std::string err;
        if (!read_file_impl(fs::path(pathStr), data, err)) {
            return fail(eng, "readFileBytes: " + err);
        }
        return eng.arrayBuffer(reinterpret_cast<const uint8_t*>(data.data()), data.size());
    }));

    sync.func("writeFile", std::function<qjs::Value(std::string, qjs::Value)>([&eng](std::string path, qjs::Value data) -> qjs::Value {
        std::vector<uint8_t> bytes;
        std::string err;
        if (!extract_write_bytes(data, bytes, err)) {
            return fail(eng, err);
        }
        if (!write_file_impl(path, bytes, err)) {
            return fail(eng, err);
        }
        return eng.undefined();
    }));

    sync.func("mkdir", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        std::error_code ec;
        fs::create_directory(fs::path(pathStr), ec);
        if (ec) {
            return fail_ec(eng, "mkdir: ", ec);
        }
        return eng.undefined();
    }));

    sync.func("mkdirRecursive", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        std::error_code ec;
        fs::create_directories(fs::path(pathStr), ec);
        if (ec) {
            return fail_ec(eng, "mkdirRecursive: ", ec);
        }
        return eng.undefined();
    }));

    sync.func("readdir", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        std::error_code ec;
        const fs::path p(pathStr);
        const fs::file_status st = fs::status(p, ec);
        if (ec) {
            return fail_ec(eng, "readdir: ", ec);
        }
        if (!fs::is_directory(st)) {
            return fail(eng, "readdir: not a directory");
        }
        auto arr = eng.array();
        for (const auto& ent : fs::directory_iterator(p, fs::directory_options::skip_permission_denied, ec)) {
            if (ec) {
                return fail_ec(eng, "readdir: ", ec);
            }
            arr.push(ent.path().filename().string());
        }
        return arr.build();
    }));

    sync.func("stat", std::function<qjs::Value(std::string)>([&eng](std::string path) -> qjs::Value {
        FsStatInfo info;
        std::string err;
        if (!fs_stat_path(path, info, err)) {
            return fail(eng, err);
        }
        return fs_stat_to_value(eng, info);
    }));

    sync.func("unlink", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        const fs::path p(pathStr);
        std::error_code ec;
        const auto sl = fs::symlink_status(p, ec);
        if (ec) {
            return fail_ec(eng, "unlink: ", ec);
        }
        if (fs::is_directory(sl) && !fs::is_symlink(sl)) {
            return fail(eng, "unlink: path is a directory");
        }
        if (!fs::remove(p, ec)) {
            return fail_ec(eng, "unlink: ", ec);
        }
        return eng.undefined();
    }));

    sync.func("rmdir", std::function<qjs::Value(std::string)>([&eng](std::string pathStr) -> qjs::Value {
        const fs::path p(pathStr);
        std::error_code ec;
        const fs::file_status st = fs::status(p, ec);
        if (ec) {
            return fail_ec(eng, "rmdir: ", ec);
        }
        if (!fs::is_directory(st)) {
            return fail(eng, "rmdir: not a directory");
        }
        if (!fs::is_empty(p, ec)) {
            return fail_ec(eng, "rmdir: ", ec);
        }
        if (!fs::remove(p, ec)) {
            return fail_ec(eng, "rmdir: ", ec);
        }
        return eng.undefined();
    }));
}

} // namespace

const char* FsPlugin::name() const {
    return "fs";
}

void FsPlugin::install(qjs::Context& ctx, qjs::Module& root) {
    qjs::Engine& eng = ctx.engine();
    auto& m = root.module("fs");

    auto one_path = [&eng](auto fn) {
        return std::function<qjs::Value(std::string)>(
            [&eng, fn](std::string path) -> qjs::Value { return fn(eng, std::move(path)); });
    };

    m.func("readFile", one_path([](qjs::Engine& e, std::string p) { return fsReadFileAsync(e, std::move(p), false); }));
    m.func("readFileBytes", one_path([](qjs::Engine& e, std::string p) { return fsReadFileAsync(e, std::move(p), true); }));

    m.func("writeFile", std::function<qjs::Value(std::string, qjs::Value)>([&eng](std::string path, qjs::Value data) -> qjs::Value {
        std::vector<uint8_t> bytes;
        std::string err;
        if (!extract_write_bytes(data, bytes, err)) {
            return eng.throwTypeError(err);
        }
        return fsWriteFileAsync(eng, std::move(path), std::move(bytes));
    }));

    m.func("mkdir", one_path([](qjs::Engine& e, std::string p) { return fsMkdirAsync(e, std::move(p), false); }));
    m.func("mkdirRecursive", one_path([](qjs::Engine& e, std::string p) { return fsMkdirAsync(e, std::move(p), true); }));
    m.func("readdir", one_path([](qjs::Engine& e, std::string p) { return fsReaddirAsync(e, std::move(p)); }));
    m.func("stat", one_path([](qjs::Engine& e, std::string p) { return fsStatAsync(e, std::move(p)); }));
    m.func("unlink", one_path([](qjs::Engine& e, std::string p) { return fsUnlinkAsync(e, std::move(p)); }));
    m.func("rmdir", one_path([](qjs::Engine& e, std::string p) { return fsRmdirAsync(e, std::move(p)); }));

    install_fs_sync(eng, m.module("sync"));
}
