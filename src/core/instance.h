#pragma once

#include "core/context.h"
#include "core/lifecycle.h"
#include "core/promise.h"
#include "core/scheduler.h"

#include <qjs/engine.h>

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <memory>

namespace qianjs {

namespace gfx {
class CanvasRegistry;
class ImageStore;
} // namespace gfx

/**
 * Owns one script run: Engine, host context, scheduler, canvases, images, and lifecycle phase.
 */
class RuntimeInstance {
public:
    RuntimeInstance();
    ~RuntimeInstance();

    RuntimeInstance(const RuntimeInstance&) = delete;
    RuntimeInstance& operator=(const RuntimeInstance&) = delete;

    void initialize();
    void shutdown();

    qjs::Engine& engine() { return engine_; }
    const qjs::Engine& engine() const { return engine_; }
    RuntimeContext& host() { return host_; }
    const RuntimeContext& host() const { return host_; }
    Scheduler& scheduler() { return scheduler_; }
    const Scheduler& scheduler() const { return scheduler_; }
    gfx::CanvasRegistry& canvases() { return *canvases_; }
    const gfx::CanvasRegistry& canvases() const { return *canvases_; }
    gfx::ImageStore& images() { return *images_; }
    const gfx::ImageStore& images() const { return *images_; }

    LifecyclePhase phase() const { return phase_; }
    bool is_running() const { return phase_is_running(phase_); }
    uint64_t generation() const { return generation_; }

    void activate();
    void deactivate();
    void begin_script_execution();

    static RuntimeInstance* current();

    bool run_file(const std::filesystem::path& path);
    bool run_bytecode(const uint8_t* data, size_t len);

    void pump_async();
    void pump_microtasks();
    void pump_once();

    void run_until_idle(std::chrono::milliseconds timeout = std::chrono::seconds(120));
    void enter_draining();

    std::unique_ptr<qjs::Promise> create_promise();
    void track_promise(qjs::Promise* p);
    void untrack_promise(qjs::Promise* p);

private:
    bool is_idle() const;
    void reject_pending_promises();

    qjs::Engine engine_;
    RuntimeContext host_;
    Scheduler scheduler_;
    PromiseRegistry promises_;
    LifecyclePhase phase_ = LifecyclePhase::Created;
    uint64_t generation_ = 0;

    std::unique_ptr<gfx::ImageStore> images_;
    std::unique_ptr<gfx::CanvasRegistry> canvases_;

    static thread_local RuntimeInstance* current_;
};

} // namespace qianjs
