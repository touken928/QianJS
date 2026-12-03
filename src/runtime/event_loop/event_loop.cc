#include "runtime/event_loop/event_loop.h"

#include "runtime/instance.h"
#include "runtime/scheduler.h"

namespace qianjs::event_loop {

namespace {

Scheduler* active_scheduler() {
    RuntimeInstance* inst = RuntimeInstance::current();
    return inst ? &inst->scheduler() : nullptr;
}

} // namespace

void ensure_started() {
    if (Scheduler* s = active_scheduler()) {
        s->ensure_started();
    }
}

void tick() {
    if (Scheduler* s = active_scheduler()) {
        s->tick();
    }
}

#if QIANJS_HAVE_ASIO
bool post_io(std::function<void()> work, std::function<void(qjs::Engine&)> on_complete) {
    if (Scheduler* s = active_scheduler()) {
        return s->post_io(std::move(work), std::move(on_complete));
    }
    return false;
}
#endif

void defer(std::function<void(qjs::Engine&)> fn) {
    if (Scheduler* s = active_scheduler()) {
        s->defer(std::move(fn));
        return;
    }
}

void run_deferred(qjs::Engine& engine) {
    if (Scheduler* s = active_scheduler()) {
        s->run_deferred(engine);
    }
}

void begin_operation() {
    if (Scheduler* s = active_scheduler()) {
        s->begin_operation();
    }
}

void end_operation() {
    if (Scheduler* s = active_scheduler()) {
        s->end_operation();
    }
}

int pending_operations() {
    if (Scheduler* s = active_scheduler()) {
        return s->pending_operations();
    }
    return 0;
}

void shutdown() {
    if (RuntimeInstance* inst = RuntimeInstance::current()) {
        inst->scheduler().shutdown(inst->engine());
    }
}

} // namespace qianjs::event_loop
