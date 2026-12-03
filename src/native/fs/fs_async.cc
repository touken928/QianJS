#include "native/fs/fs_async.h"

#include "native/fs/fs_stat_js.h"
#include "runtime/event_loop/event_loop.h"
#include "runtime/promise_track.h"

#include <qjs/engine.h>
#include <qjs/object.h>

#include <climits>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {

namespace fs = std::filesystem;

qjs::Value dispatch_fs_io(qjs::Engine& engine, std::function<void()> work,
                          std::function<void(qjs::Engine&, const std::shared_ptr<qjs::Promise>&)> on_complete) {
    auto ph = qianjs::promise::create_shared(engine);
    if (!ph) {
        return {};
    }

    const bool posted = qianjs::event_loop::post_io(std::move(work),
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

} // namespace

qjs::Value fsReadFileAsync(qjs::Engine& engine, std::string path, bool asBuffer) {
    struct Result {
        bool ok = false;
        std::string data;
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
            if (fs::is_directory(st)) {
                res->err = "EISDIR: illegal operation on a directory";
                return;
            }
            const auto sz_u = fs::file_size(p, ec);
            if (ec) {
                res->err = ec.message();
                return;
            }
            if (sz_u > static_cast<std::uintmax_t>(SIZE_MAX)) {
                res->err = "file too large";
                return;
            }
            const std::size_t sz = static_cast<std::size_t>(sz_u);
            if (sz == 0) {
                res->data.clear();
                res->ok = true;
                return;
            }
            std::ifstream in(p, std::ios::binary);
            if (!in) {
                res->err = "cannot open file for reading";
                return;
            }
            res->data.resize(sz);
            in.read(res->data.data(), static_cast<std::streamsize>(sz));
            if (!in || static_cast<std::size_t>(in.gcount()) != sz) {
                res->data.clear();
                res->err = "failed to read file";
                return;
            }
            res->ok = true;
        },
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
        [path = std::move(path), data = std::move(data), res]() {
            std::ofstream out(path, std::ios::binary | std::ios::trunc);
            if (!out) {
                res->err = "cannot open file for write";
                return;
            }
            if (!data.empty()) {
                out.write(reinterpret_cast<const char*>(data.data()), static_cast<std::streamsize>(data.size()));
            }
            if (!out) {
                res->err = "write failed";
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
            for (const auto& ent : fs::directory_iterator(p, ec)) {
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
