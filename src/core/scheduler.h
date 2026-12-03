#pragma once

#include "core/lifecycle.h"

#include <qjs/engine.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace asio {
class io_context;
class thread_pool;
} // namespace asio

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

    void ensure_started();
    void tick();
    bool post_io(std::function<void()> work, std::function<void(qjs::Engine&)> on_complete);

    void defer(std::function<void(qjs::Engine&)> fn);
    void run_deferred(qjs::Engine& engine);

    void begin_operation();
    void end_operation();
    int pending_operations() const;
    bool has_pending_deferred() const;
    bool has_pending_work() const;

    bool add_timer(qjs::Value callback, int64_t delay_ms, bool repeat, int64_t& out_id);
    void cancel_timer(int64_t id);

    double now_ms() const;

    int64_t request_animation_frame(qjs::Value callback);
    void cancel_animation_frame(int64_t id);
    bool has_pending_raf() const;
    void flush_animation_frames(qjs::Engine& engine);

    void shutdown(qjs::Engine& engine);

private:
    struct TimerEntry;

    void run_timer_callback(qjs::Engine& engine, const std::shared_ptr<TimerEntry>& entry);
    void arm_timer(const std::shared_ptr<TimerEntry>& entry);

    LifecyclePhase phase_ = LifecyclePhase::Created;
    RuntimeInstance* owner_ = nullptr;

    mutable std::mutex defer_mu_;
    std::vector<std::function<void(qjs::Engine&)>> defer_pending_;

    std::atomic<int> pending_ops_{0};

    std::mutex loop_mu_;
    std::unique_ptr<asio::io_context> io_ctx_;
    std::unique_ptr<asio::thread_pool> io_pool_;

    std::mutex timer_mu_;
    std::unordered_map<int64_t, std::shared_ptr<TimerEntry>> timers_;
    int64_t next_timer_id_ = 1;

    struct RafEntry {
        int64_t id = 0;
        qjs::Value callback{};
    };
    mutable std::mutex raf_mu_;
    std::vector<RafEntry> raf_pending_;
    std::unordered_set<int64_t> raf_cancelled_;
    int64_t next_raf_id_ = 1;
    std::chrono::steady_clock::time_point start_time_{std::chrono::steady_clock::now()};
};

} // namespace qianjs
