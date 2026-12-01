/******************************************************************************
 * 5G-MAG Reference Tools: MBSF: EventThreadCall unit test
 ******************************************************************************
 * License: 5G-MAG Public License (v1.0)
 * Authors: Jordi J. Gimenez (5G-MAG)
 * Copyright: (C) 2026 5G-MAG Association
 *
 * For full license terms please see the LICENSE file distributed with this
 * program. If this file is missing then the license can be retrieved from
 * https://www.5g-mag.com/license
 */

/* Covers EventThreadCall, which the MBS-5 handler uses to read the MBSF's model of MBS User Services on the
 * event thread, the only thread that changes it. The event thread is stood in for by a worker thread that runs
 * the tasks it is given one at a time, as the real one does.
 *
 * The last case runs many calling threads against a worker that changes a std::map between the calls; its
 * value is under ThreadSanitizer (meson setup -Db_sanitize=thread), where a read of the map from a calling
 * thread would be reported as a race. Without the sanitizer it shows that nothing crashes and that every
 * answer is one the worker produced.
 */

#include "EventThreadCall.hh"

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <map>
#include <mutex>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace com::fiveg_mag::ref_tools::mbsf;
using namespace std::chrono_literals;

static int g_pass = 0;
static int g_fail = 0;

static void check(bool ok, const std::string &what)
{
    if (ok) { g_pass++; printf("INFO: %s passed.\n", what.c_str()); }
    else    { g_fail++; printf("FAIL: %s\n", what.c_str()); }
}

/* A stand-in for the event thread: tasks queued with post() run one at a time on its own thread. */
class Worker {
public:
    Worker() : m_thread([this]() { loop(); }) {}
    ~Worker() { stop(); }

    bool post(std::function<void()> task)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_refuse || m_stopped) return false;
        m_queue.push_back(std::move(task));
        m_cv.notify_one();
        return true;
    }
    EventThreadCall::Post poster() { return [this](std::function<void()> t) { return post(std::move(t)); }; }

    void refuse(bool r) { std::lock_guard<std::mutex> lock(m_mutex); m_refuse = r; }
    // While paused, tasks are queued but not started.
    void pause(bool p) { std::lock_guard<std::mutex> lock(m_mutex); m_paused = p; m_cv.notify_all(); }
    // Drop what is queued without running it, as an event queue torn down at shutdown does.
    void dropQueued() { std::lock_guard<std::mutex> lock(m_mutex); m_queue.clear(); }
    std::thread::id id() const { return m_thread.get_id(); }
    void stop()
    {
        { std::lock_guard<std::mutex> lock(m_mutex); m_stopped = true; m_paused = false; m_cv.notify_all(); }
        if (m_thread.joinable()) m_thread.join();
    }

private:
    void loop()
    {
        std::unique_lock<std::mutex> lock(m_mutex);
        while (true) {
            m_cv.wait(lock, [this]() { return m_stopped || (!m_paused && !m_queue.empty()); });
            if (m_stopped && m_queue.empty()) return;
            if (m_paused) continue;
            auto task = std::move(m_queue.front());
            m_queue.pop_front();
            lock.unlock();
            task();
            lock.lock();
        }
    }

    std::mutex m_mutex;
    std::condition_variable m_cv;
    std::deque<std::function<void()> > m_queue;
    bool m_refuse = false;
    bool m_paused = false;
    bool m_stopped = false;
    std::thread m_thread;
};

int main()
{
    {
        Worker worker;
        auto r = EventThreadCall::run<int>(worker.poster(), []() { return 42; }, 5s);
        check(r.has_value() && *r == 42, "the result of the function is returned to the caller");

        std::thread::id ran_on;
        auto q = EventThreadCall::run<int>(worker.poster(), [&ran_on]() { ran_on = std::this_thread::get_id(); return 1; }, 5s);
        check(q.has_value() && ran_on == worker.id() && ran_on != std::this_thread::get_id(),
              "the function runs on the event thread and not on the calling thread");

        auto s = EventThreadCall::run<std::string>(worker.poster(), []() { return std::string("a long enough string to leave the small buffer behind"); }, 5s);
        check(s.has_value() && *s == "a long enough string to leave the small buffer behind", "a result that owns memory comes back intact");
    }

    {
        Worker worker;
        worker.refuse(true);
        bool ran = false;
        auto r = EventThreadCall::run<int>(worker.poster(), [&ran]() { ran = true; return 1; }, 5s);
        worker.refuse(false);
        check(!r.has_value(), "a task that cannot be queued gives no result");
        check(!ran, "and the function is not run");
    }

    {
        Worker worker;
        worker.pause(true);
        std::atomic<int> ran{0};
        auto r = EventThreadCall::run<int>(worker.poster(), [&ran]() { ran++; return 1; }, 100ms);
        check(!r.has_value(), "a function that has not started when the time limit passes gives no result");
        worker.pause(false);
        // The queued task now reaches the worker; it has to find that the caller has gone and run nothing.
        auto fence = EventThreadCall::run<int>(worker.poster(), []() { return 0; }, 5s);
        check(fence.has_value() && ran == 0, "and it is never run when it reaches the event thread late");
    }

    {
        Worker worker;
        worker.pause(true);
        auto r = EventThreadCall::run<int>(worker.poster(), []() { return 1; }, 100ms);
        worker.dropQueued();
        worker.pause(false);
        check(!r.has_value(), "a task dropped by a queue that is torn down gives no result");
    }

    {
        Worker worker;
        std::string caller_data = "before";
        // The function starts at once and takes longer than the time limit. It uses the caller's data, so the
        // caller has to wait for it instead of leaving.
        auto r = EventThreadCall::run<int>(worker.poster(), [&caller_data]() {
            std::this_thread::sleep_for(300ms);
            caller_data = "after";
            return 7;
        }, 100ms);
        check(r.has_value() && *r == 7 && caller_data == "after", "a function that has started is waited for beyond the time limit");
    }

    {
        Worker worker;
        bool thrown = false;
        try {
            EventThreadCall::run<int>(worker.poster(), []() -> int { throw std::runtime_error("model read failed"); }, 5s);
        } catch (const std::runtime_error &e) {
            thrown = std::string(e.what()) == "model read failed";
        }
        check(thrown, "an exception of the function is thrown again on the calling thread");
        auto after = EventThreadCall::run<int>(worker.poster(), []() { return 3; }, 5s);
        check(after.has_value() && *after == 3, "and the event thread goes on serving calls");
    }

    {
        // The worker owns a map and changes it between the calls, as the event thread changes the services;
        // the calling threads only ever read it through the worker.
        Worker worker;
        std::map<int, std::string> model;     // touched only on the worker thread
        std::atomic<bool> stop{false};
        std::atomic<long> inconsistent{0};
        std::atomic<long> answered{0};

        std::thread writer([&]() {
            int n = 0;
            while (!stop) {
                auto done = EventThreadCall::run<int>(worker.poster(), [&model, &n]() {
                    if ((n % 3) == 2) model.erase(n - 2); else model[n] = std::to_string(n);
                    n++;
                    return 0;
                }, 5s);
                if (!done) inconsistent++;
            }
        });
        std::vector<std::thread> readers;
        for (int t = 0; t < 6; t++) {
            readers.emplace_back([&]() {
                for (int i = 0; i < 400; i++) {
                    auto r = EventThreadCall::run<long>(worker.poster(), [&model]() {
                        long sum = 0;
                        for (const auto &[k, v] : model) {
                            if (std::to_string(k) != v) return -1L;
                            sum++;
                        }
                        return sum;
                    }, 5s);
                    if (!r || *r < 0) inconsistent++; else answered++;
                }
            });
        }
        for (auto &t : readers) t.join();
        stop = true;
        writer.join();
        check(inconsistent == 0 && answered == 6 * 400, "6 reading threads and a changing model: every one of 2400 answers is a consistent read");
    }

    printf("Test: EventThreadCall Pass: %d Fail: %d\n", g_pass, g_fail);
    return g_fail == 0 ? 0 : 1;
}

/* vim:ts=8:sts=4:sw=4:expandtab:
 */
