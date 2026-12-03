#pragma once

#include "runtime/lifecycle.h"

#include <qjs/engine.h>

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <vector>

#if QIANJS_HAVE_ASIO
namespace asio {
class io_context;
class thread_pool;
} // namespace asio
#endif

namespace qianjs {

class RuntimeInstance;

class Scheduler {
public:
    Scheduler();
    ~Scheduler();

    Scheduler(const Scheduler&) = delete;
    Scheduler& operator=(const Scheduler&) = delete;

    void bind_runtime(RuntimeInstance* owner) { owner_ = owner; }

    void set_phase(LifecyclePhase phase) { phase_ = phase; }
    LifecyclePhase phase() const { return phase_; }

#if QIANJS_HAVE_ASIO
    void ensure_started();
    void tick();
    bool post_io(std::function<void()> work, std::function<void(qjs::Engine&)> on_complete);
#else
    void ensure_started() {}
    void tick() {}
    bool post_io(std::function<void()>, std::function<void(qjs::Engine&)>) { return false; }
#endif

    void defer(std::function<void(qjs::Engine&)> fn);
    void run_deferred(qjs::Engine& engine);

    void begin_operation();
    void end_operation();
    int pending_operations() const;
    bool has_pending_deferred() const;
    /** Native I/O/timer ops plus queued defer callbacks. */
    bool has_pending_work() const;

    /** Returns false if new timers are not accepted (Draining/Shutdown). */
    bool add_timer(qjs::Value callback, int64_t delay_ms, bool repeat, int64_t& out_id);
    void cancel_timer(int64_t id);

    /** Stop timers, drop deferred queue; free timer callbacks on `engine` when ctx is valid. */
    void shutdown(qjs::Engine& engine);

private:
    struct TimerEntry;

    void run_timer_callback(qjs::Engine& engine, const std::shared_ptr<TimerEntry>& entry);

#if QIANJS_HAVE_ASIO
    void arm_timer(const std::shared_ptr<TimerEntry>& entry);
#endif

    LifecyclePhase phase_ = LifecyclePhase::Created;
    RuntimeInstance* owner_ = nullptr;

    mutable std::mutex defer_mu_;
    std::vector<std::function<void(qjs::Engine&)>> defer_pending_;

    std::atomic<int> pending_ops_{0};

#if QIANJS_HAVE_ASIO
    std::mutex loop_mu_;
    std::unique_ptr<asio::io_context> io_ctx_;
    std::unique_ptr<asio::thread_pool> io_pool_;
#endif

    std::mutex timer_mu_;
    std::unordered_map<int64_t, std::shared_ptr<TimerEntry>> timers_;
    int64_t next_timer_id_ = 1;
};

} // namespace qianjs
