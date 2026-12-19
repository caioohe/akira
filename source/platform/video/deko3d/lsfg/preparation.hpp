// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <atomic>
#include <memory>
#include <mutex>
#include <string>
#include <utility>

namespace akira::lsfg_runtime {
// The compiler and its cache have a single owner across reconnections.
// No renderer, decoder, settings or GPU handles may be captured by this job.
template<class Engine, class Worker>
class Preparation {
    std::mutex mutex;
    Worker worker;
    bool running = false;
    bool performance = true;
    unsigned divisor = 4;
    std::atomic<bool> finished{false};
    std::unique_ptr<Engine> result;
    std::string failure;
    static void compile(void* data) {
        auto& job = *static_cast<Preparation*>(data);
        job.result = Engine::prepare(job.performance, job.divisor,
            "sdmc:/switch/akira/lsfg/Lossless.dll", "sdmc:/switch/akira/lsfg", job.failure);
        job.finished.store(true, std::memory_order_release);
    }
public:
    ~Preparation() { if (running) worker.join(); }

    // Called only while configuring a stream or recording a fresh frame.
    // Return false while pending. A completed job is consumed only once.
    bool poll(bool perf, unsigned flow, std::unique_ptr<Engine>& out, std::string& error) {
        std::lock_guard lock(mutex);
        if (running) {
            if (!finished.load(std::memory_order_acquire)) return false;
            worker.join();
            running = false;
            if (performance == perf && divisor == flow) {
                out = std::move(result);
                error = std::move(failure);
                return true;
            }
            result.reset();
        }
        failure.clear();
        performance = perf;
        divisor = flow;
        finished.store(false, std::memory_order_relaxed);
        running = worker.start(compile, this);
        if (!running) error = "cannot start the LSFG shader worker";
        return !running;
    }
};
}
