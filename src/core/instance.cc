#include "core/instance.h"

#include "core/embed.h"
#include "gfx/image.h"
#include "gfx/window.h"
#include "modules/builtins.h"

#include <iostream>
#include <thread>

namespace qianjs {

thread_local RuntimeInstance* RuntimeInstance::current_ = nullptr;

RuntimeInstance::RuntimeInstance() {
    scheduler_.bind_runtime(this);
    images_ = std::make_unique<gfx::ImageStore>();
    canvases_ = std::make_unique<gfx::CanvasRegistry>(images_.get());
}

RuntimeInstance::~RuntimeInstance() {
    deactivate();
    if (phase_ != LifecyclePhase::Destroyed && phase_ != LifecyclePhase::Created) {
        shutdown();
    }
}

void RuntimeInstance::activate() {
    current_ = this;
}

void RuntimeInstance::begin_script_execution() {
    activate();
    phase_ = LifecyclePhase::Running;
    scheduler_.set_phase(LifecyclePhase::Running);
}

void RuntimeInstance::deactivate() {
    if (current_ == this) {
        current_ = nullptr;
    }
}

RuntimeInstance* RuntimeInstance::current() {
    return current_;
}

void RuntimeInstance::initialize() {
    if (phase_ != LifecyclePhase::Created) {
        return;
    }

    activate();
    engine_.setHost<RuntimeInstance>(this);
    modules::install_builtins(engine_);

    scheduler_.set_phase(LifecyclePhase::Initialized);
    phase_ = LifecyclePhase::Initialized;
    scheduler_.ensure_started();
}

std::unique_ptr<qjs::Promise> RuntimeInstance::create_promise() {
    auto p = engine_.createPromise();
    if (p) {
        promises_.track(p.get());
    }
    return p;
}

void RuntimeInstance::track_promise(qjs::Promise* p) {
    promises_.track(p);
}

void RuntimeInstance::untrack_promise(qjs::Promise* p) {
    promises_.untrack(p);
}

void RuntimeInstance::reject_pending_promises() {
    promises_.reject_all("Runtime shut down", "ESHUTDOWN");
}

void RuntimeInstance::shutdown() {
    if (phase_ == LifecyclePhase::Destroyed || phase_ == LifecyclePhase::Created) {
        return;
    }

    deactivate();
    ++generation_;

    if (canvases_) {
        canvases_->destroy_all();
    }
    if (images_) {
        images_->clear();
    }
    reject_pending_promises();

    scheduler_.set_phase(LifecyclePhase::Shutdown);
    phase_ = LifecyclePhase::Shutdown;
    scheduler_.shutdown(engine_);

    phase_ = LifecyclePhase::Destroyed;
}

bool RuntimeInstance::run_file(const std::filesystem::path& path) {
    if (phase_ != LifecyclePhase::Initialized) {
        return false;
    }
    const std::string code = Embed::readTextFile(path);
    if (code.empty()) {
        return false;
    }
    begin_script_execution();
    const bool ok = engine_.evalModule(path.string(), code).success;
    if (!ok) {
        enter_draining();
        run_until_idle(std::chrono::seconds(5));
    }
    return ok;
}

bool RuntimeInstance::run_bytecode(const uint8_t* data, size_t len) {
    if (phase_ != LifecyclePhase::Initialized) {
        return false;
    }
    begin_script_execution();
    const bool ok = engine_.runBytecode(data, len).success;
    if (!ok) {
        enter_draining();
        run_until_idle(std::chrono::seconds(5));
    }
    return ok;
}

void RuntimeInstance::pump_async() {
    if (!phase_allows_js(phase_)) {
        return;
    }
    scheduler_.tick();
    scheduler_.run_deferred(engine_);
}

void RuntimeInstance::pump_microtasks() {
    if (!phase_allows_js(phase_)) {
        return;
    }
    engine_.pumpMicrotasks();
}

void RuntimeInstance::pump_once() {
    pump_async();
    pump_microtasks();
}

bool RuntimeInstance::is_idle() const {
    return !scheduler_.has_pending_work() && !scheduler_.has_pending_raf() && !engine_.isJobPending();
}

void RuntimeInstance::enter_draining() {
    if (phase_ == LifecyclePhase::Running) {
        phase_ = LifecyclePhase::Draining;
        scheduler_.set_phase(LifecyclePhase::Draining);
    }
}

void RuntimeInstance::run_until_idle(std::chrono::milliseconds timeout) {
    enter_draining();
    activate();

    using clock = std::chrono::steady_clock;
    constexpr auto kFrameInterval = std::chrono::microseconds(16667);
    const auto deadline = clock::now() + timeout;
    auto last_raf = clock::now() - std::chrono::milliseconds(16);
    int idle_rounds = 0;

    while (clock::now() < deadline) {
        if (canvases_ && canvases_->has_open_canvases()) {
            canvases_->pump_and_dispatch(engine_);
        }
        pump_once();

        if (scheduler_.has_pending_raf()) {
            const bool headless = gfx::PlatformCanvas::env_null_ui_enabled() ||
                                  (canvases_ && canvases_->all_null_mode());
            const auto now = clock::now();
            if (headless || (now - last_raf) >= kFrameInterval) {
                last_raf = now;
                scheduler_.flush_animation_frames(engine_);
                pump_microtasks();
                if (canvases_) {
                    canvases_->present_dirty();
                }
                idle_rounds = 0;
                continue;
            }
        } else if (canvases_) {
            canvases_->present_dirty();
        }

        if (is_idle()) {
            if (++idle_rounds >= 3) {
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            continue;
        }
        idle_rounds = 0;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }

    std::cerr << "Warning: timed out while waiting for pending native I/O to finish\n";
}

} // namespace qianjs
