#pragma once

#include <qjs/engine.h>
#include <qjs/promise.h>

#include <memory>
#include <unordered_set>

namespace qianjs {

/** Tracks native promises until resolve/reject + release. */
class PromiseRegistry {
public:
    void track(qjs::Promise* p);
    void untrack(qjs::Promise* p);
    void reject_all(const char* message, const char* code = "ESHUTDOWN");

private:
    std::unordered_set<qjs::Promise*> pending_;
};

namespace promise {

std::unique_ptr<qjs::Promise> create(qjs::Engine& engine);
void release(qjs::Promise* p);
std::shared_ptr<qjs::Promise> create_shared(qjs::Engine& engine);

} // namespace promise

} // namespace qianjs
