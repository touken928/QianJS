#pragma once

namespace qianjs {

enum class LifecyclePhase {
    Created,
    Initialized,
    Running,
    Draining,
    Shutdown,
    Destroyed,
};

inline bool phase_allows_js(LifecyclePhase p) {
    return p == LifecyclePhase::Running || p == LifecyclePhase::Draining;
}

inline bool phase_is_running(LifecyclePhase p) {
    return p == LifecyclePhase::Running;
}

} // namespace qianjs
