#pragma once

#include <qjs/engine.h>

#include <functional>

namespace qianjs::event_loop {

/**
 * Host-side event driver. With `QIANJS_HAVE_ASIO`, backed by standalone Asio (`asio::io_context` +
 * `asio::thread_pool`); otherwise `tick` / `ensure_started` / `post_io` are no-ops.
 */

/** Idempotent; ensures the Asio context/pool exist when Asio is enabled. */
void ensure_started();

/** One non-blocking pass (`asio::io_context::poll()`) when Asio is enabled; otherwise a no-op. */
void tick();

#if QIANJS_HAVE_ASIO
/**
 * Dispatch blocking `work` on the Asio thread pool and run `on_complete` on the JS main thread via `defer`.
 */
bool post_io(std::function<void()> work, std::function<void(qjs::Engine&)> on_complete);
#endif

/**
 * Queue work that must run on the JS thread (Promise settle, engine APIs).
 * Safe to call from worker threads; runs on the next `run_deferred`.
 */
void defer(std::function<void(qjs::Engine&)> fn);

void run_deferred(qjs::Engine& engine);

/** Book-keeping for async ops so the host knows when the process can go idle. */
void begin_operation();
void end_operation();
int pending_operations();

void shutdown();

} // namespace qianjs::event_loop
