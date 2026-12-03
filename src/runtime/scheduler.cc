#include "runtime/scheduler.h"

#include "runtime/instance.h"

#include <atomic>
#include <chrono>
#include <iostream>
#include <utility>

#if QIANJS_HAVE_ASIO
#include <asio/io_context.hpp>
#include <asio/post.hpp>
#include <asio/steady_timer.hpp>
#include <asio/thread_pool.hpp>

namespace {
void cancel_steady_timer(asio::steady_timer* timer) noexcept {
    if (!timer) {
        return;
    }
    try {
        timer->cancel();
    } catch (...) {
    }
}
} // namespace
#endif

namespace qianjs {

struct Scheduler::TimerEntry {
    Scheduler* owner = nullptr;
    int64_t id = 0;
    int64_t delay_ms = 0;
    bool repeat = false;
    bool cancelled = false;
    qjs::Value callback{};
#if QIANJS_HAVE_ASIO
    std::unique_ptr<asio::steady_timer> timer;
#endif
};

Scheduler::Scheduler() = default;

Scheduler::~Scheduler() {
#if QIANJS_HAVE_ASIO
    {
        std::lock_guard<std::mutex> lock(timer_mu_);
        for (auto& [_, entry] : timers_) {
            if (entry) {
                entry->cancelled = true;
                if (entry->timer) {
                    cancel_steady_timer(entry->timer.get());
                    entry->timer.reset();
                }
            }
        }
        timers_.clear();
    }
    std::unique_ptr<asio::thread_pool> pool_to_join;
    {
        std::lock_guard<std::mutex> lock(loop_mu_);
        pool_to_join = std::move(io_pool_);
        if (io_ctx_) {
            io_ctx_->stop();
        }
    }
    if (pool_to_join) {
        pool_to_join->stop();
        pool_to_join->join();
    }
#endif
}

#if QIANJS_HAVE_ASIO

void Scheduler::ensure_started() {
    std::lock_guard<std::mutex> lock(loop_mu_);
    if (!io_ctx_) {
        io_ctx_ = std::make_unique<asio::io_context>();
    }
    if (!io_pool_) {
        io_pool_ = std::make_unique<asio::thread_pool>(4);
    }
}

void Scheduler::tick() {
    ensure_started();
    asio::io_context* ctx = nullptr;
    {
        std::lock_guard<std::mutex> lock(loop_mu_);
        ctx = io_ctx_.get();
    }
    if (ctx) {
        if (ctx->stopped()) {
            ctx->restart();
        }
        ctx->poll();
    }
}

bool Scheduler::post_io(std::function<void()> work, std::function<void(qjs::Engine&)> on_complete) {
    if (!phase_allows_js(phase_)) {
        return false;
    }
    ensure_started();
    asio::thread_pool* pool = nullptr;
    {
        std::lock_guard<std::mutex> lock(loop_mu_);
        pool = io_pool_.get();
    }
    if (!pool) {
        return false;
    }
    begin_operation();
    asio::post(*pool, [this, work = std::move(work), on_complete = std::move(on_complete)]() mutable {
        work();
        this->defer([on_complete = std::move(on_complete)](qjs::Engine& eng) mutable {
            on_complete(eng);
        });
        this->end_operation();
    });
    return true;
}

void Scheduler::arm_timer(const std::shared_ptr<TimerEntry>& entry) {
    if (!entry || !entry->timer || entry->cancelled) {
        return;
    }
    entry->timer->expires_after(std::chrono::milliseconds(entry->delay_ms));
    std::weak_ptr<TimerEntry> weak = entry;
    entry->timer->async_wait([this, weak](const asio::error_code& ec) {
        if (ec) {
            return;
        }
        auto e = weak.lock();
        if (!e || e->cancelled || !phase_allows_js(phase_)) {
            return;
        }
        if (e->repeat) {
            arm_timer(e);
        }
        this->defer([this, e](qjs::Engine& eng) { this->run_timer_callback(eng, e); });
    });
}

#endif // QIANJS_HAVE_ASIO

void Scheduler::defer(std::function<void(qjs::Engine&)> fn) {
    if (!phase_allows_js(phase_)) {
        return;
    }
    const uint64_t gen = owner_ ? owner_->generation() : 0;
    RuntimeInstance* owner = owner_;
    std::lock_guard<std::mutex> lock(defer_mu_);
    defer_pending_.push_back(
        [gen, owner, fn = std::move(fn)](qjs::Engine& e) mutable {
            if (owner && owner->generation() != gen) {
                return;
            }
            fn(e);
        });
}

void Scheduler::run_deferred(qjs::Engine& engine) {
    if (!phase_allows_js(phase_)) {
        return;
    }
    std::vector<std::function<void(qjs::Engine&)>> batch;
    {
        std::lock_guard<std::mutex> lock(defer_mu_);
        batch.swap(defer_pending_);
    }
    for (auto& f : batch) {
        if (!phase_allows_js(phase_)) {
            break;
        }
        f(engine);
    }
}

void Scheduler::begin_operation() {
    pending_ops_.fetch_add(1, std::memory_order_relaxed);
}

void Scheduler::end_operation() {
    pending_ops_.fetch_sub(1, std::memory_order_relaxed);
}

int Scheduler::pending_operations() const {
    return pending_ops_.load(std::memory_order_relaxed);
}

bool Scheduler::has_pending_work() const {
    return pending_operations() > 0 || has_pending_deferred();
}

bool Scheduler::has_pending_deferred() const {
    std::lock_guard<std::mutex> lock(defer_mu_);
    return !defer_pending_.empty();
}

void Scheduler::run_timer_callback(qjs::Engine& engine, const std::shared_ptr<TimerEntry>& entry) {
    if (!entry || entry->cancelled || !phase_allows_js(phase_)) {
        return;
    }
    if (!entry->callback.isFunction()) {
        return;
    }

    auto ret = engine.call(entry->callback);
    if (!ret.success) {
        std::cerr << "timers callback exception\n";
    }

    if (!entry->repeat) {
        entry->cancelled = true;
#if QIANJS_HAVE_ASIO
        if (entry->timer) {
            cancel_steady_timer(entry->timer.get());
        }
#endif
        {
            std::lock_guard<std::mutex> lock(timer_mu_);
            auto it = timers_.find(entry->id);
            if (it != timers_.end() && it->second.get() == entry.get()) {
                timers_.erase(it);
            }
        }
        entry->callback = {};
        end_operation();
    }
}

bool Scheduler::add_timer(qjs::Value callback, int64_t delay_ms, bool repeat, int64_t& out_id) {
    if (!phase_allows_new_async(phase_)) {
        return false;
    }

#if !QIANJS_HAVE_ASIO
    (void)callback;
    (void)delay_ms;
    (void)repeat;
    (void)out_id;
    return false;
#else
    ensure_started();

    if (delay_ms < 0) {
        delay_ms = 0;
    }
    if (repeat && delay_ms == 0) {
        delay_ms = 1;
    }

    asio::io_context* ctx = nullptr;
    {
        std::lock_guard<std::mutex> lock(loop_mu_);
        ctx = io_ctx_.get();
    }
    if (!ctx) {
        return false;
    }

    auto entry = std::make_shared<TimerEntry>();
    entry->owner = this;
    entry->id = next_timer_id_++;
    entry->delay_ms = delay_ms;
    entry->repeat = repeat;
    entry->callback = std::move(callback);
    entry->timer = std::make_unique<asio::steady_timer>(*ctx);

    {
        std::lock_guard<std::mutex> lock(timer_mu_);
        timers_[entry->id] = entry;
    }

    begin_operation();
    arm_timer(entry);
    out_id = entry->id;
    return true;
#endif
}

void Scheduler::cancel_timer(int64_t id) {
    std::shared_ptr<TimerEntry> entry;
    {
        std::lock_guard<std::mutex> lock(timer_mu_);
        auto it = timers_.find(id);
        if (it == timers_.end()) {
            return;
        }
        entry = it->second;
        timers_.erase(it);
    }

    if (!entry || entry->cancelled) {
        return;
    }
    entry->cancelled = true;
#if QIANJS_HAVE_ASIO
    if (entry->timer) {
        cancel_steady_timer(entry->timer.get());
    }
#endif
    end_operation();
    defer([entry](qjs::Engine&) { entry->callback = {}; });
}

void Scheduler::shutdown(qjs::Engine& engine) {
    (void)engine;
    phase_ = LifecyclePhase::Shutdown;

    std::vector<std::shared_ptr<TimerEntry>> remaining;
    {
        std::lock_guard<std::mutex> lock(timer_mu_);
        remaining.reserve(timers_.size());
        for (auto& [_, t] : timers_) {
            remaining.push_back(t);
        }
        timers_.clear();
    }

    for (auto& entry : remaining) {
        if (!entry) {
            continue;
        }
        entry->cancelled = true;
#if QIANJS_HAVE_ASIO
        if (entry->timer) {
            cancel_steady_timer(entry->timer.get());
            entry->timer.reset();
        }
#endif
        entry->callback = {};
    }

#if QIANJS_HAVE_ASIO
    std::unique_ptr<asio::thread_pool> pool_to_join;
    {
        std::lock_guard<std::mutex> lock(loop_mu_);
        pool_to_join = std::move(io_pool_);
        if (io_ctx_) {
            io_ctx_->stop();
        }
    }
    if (pool_to_join) {
        pool_to_join->stop();
        pool_to_join->join();
    }
#endif

    {
        std::lock_guard<std::mutex> lock(defer_mu_);
        defer_pending_.clear();
    }

    pending_ops_.store(0, std::memory_order_relaxed);
}

} // namespace qianjs
