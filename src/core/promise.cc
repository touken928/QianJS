#include "core/promise.h"

#include "core/instance.h"

#include <utility>
#include <vector>

namespace qianjs {

void PromiseRegistry::track(qjs::Promise* p) {
    if (p) {
        pending_.insert(p);
    }
}

void PromiseRegistry::untrack(qjs::Promise* p) {
    if (p) {
        pending_.erase(p);
    }
}

void PromiseRegistry::reject_all(const char* message, const char* code) {
    std::vector<qjs::Promise*> copy(pending_.begin(), pending_.end());
    for (qjs::Promise* p : copy) {
        if (p) {
            p->reject(message, code ? code : "");
        }
    }
    pending_.clear();
}

namespace promise {

std::unique_ptr<qjs::Promise> create(qjs::Engine& engine) {
    auto p = engine.createPromise();
    if (RuntimeInstance* inst = RuntimeInstance::current()) {
        if (p) {
            inst->track_promise(p.get());
        }
    }
    return p;
}

void release(qjs::Promise* p) {
    if (RuntimeInstance* inst = RuntimeInstance::current()) {
        inst->untrack_promise(p);
    }
}

std::shared_ptr<qjs::Promise> create_shared(qjs::Engine& engine) {
    auto p = create(engine);
    if (!p) {
        return nullptr;
    }
    return std::shared_ptr<qjs::Promise>(std::move(p));
}

} // namespace promise

} // namespace qianjs
