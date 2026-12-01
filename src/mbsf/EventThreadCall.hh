#ifndef _MBSF_EVENT_THREAD_CALL_HH_
#define _MBSF_EVENT_THREAD_CALL_HH_
/******************************************************************************
 * 5G-MAG Reference Tools: MBS Function: Run a function on the event thread
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */
#include <chrono>
#include <condition_variable>
#include <exception>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

#include "common.hh"

MBSF_NAMESPACE_START

/** Run a function on the Open5GS event thread and give its result to the thread that asked.
 *
 * The MBSF's model of MBS User Services and Ingest Sessions is created, changed and deleted only on the
 * event thread. A handler that runs on another thread (the MBS-5 handler runs on the HTTP server's own
 * thread) and has to read that model asks the event thread to make the read, and waits for the answer, so
 * that no other thread walks a container or an attribute while the event thread changes it.
 *
 * The waiting thread gives up after a time limit. A function that has not started by then is never run,
 * and a late task finds that out before touching anything of the caller's; a function that has started is
 * waited for, because it may be using the caller's data.
 */
class EventThreadCall {
public:
    /** Hand a task to the event thread. Returns false when the task could not be queued. */
    using Post = std::function<bool(std::function<void()>)>;

    /** Run `fn` through `post` and wait up to `timeout` for its result.
     *
     * \return the result of `fn`, or std::nullopt when the task could not be queued or did not start in time.
     *         An exception thrown by `fn` is thrown again here, on the calling thread.
     */
    template <typename R>
    static std::optional<R> run(const Post &post, std::function<R()> fn, std::chrono::milliseconds timeout)
    {
        auto state = std::make_shared<State>();
        std::optional<R> result;
        std::optional<R> *out = &result;

        const bool queued = post([state, fn = std::move(fn), out]() {
            std::lock_guard<std::mutex> lock(state->mutex);
            if (state->abandoned) return;   // the caller has gone: `out` and the caller's data are not ours to touch
            try {
                out->emplace(fn());
            } catch (...) {
                state->error = std::current_exception();
            }
            state->done = true;
            state->cv.notify_all();
        });
        if (!queued) return std::nullopt;

        std::unique_lock<std::mutex> lock(state->mutex);
        if (!state->cv.wait_for(lock, timeout, [&state]() { return state->done; })) {
            // The task holds the mutex while it runs, so getting here means it has not started.
            state->abandoned = true;
            return std::nullopt;
        }
        if (state->error) std::rethrow_exception(state->error);
        return result;
    }

private:
    struct State {
        std::mutex mutex;
        std::condition_variable cv;
        bool done = false;
        bool abandoned = false;
        std::exception_ptr error;
    };
};

MBSF_NAMESPACE_STOP

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
#endif /* _MBSF_EVENT_THREAD_CALL_HH_ */
