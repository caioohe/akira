// SPDX-License-Identifier: GPL-3.0-or-later
#include "preparation.hpp"
#include <cassert>
#include <chrono>
#include <thread>

struct Worker {
    static inline bool fail = false;
    std::thread thread;
    bool start(void (*fn)(void*), void* data) {
        if (fail) return false;
        thread = std::thread(fn, data);
        return true;
    }
    void join() { thread.join(); }
};
struct Engine {
    static inline std::atomic<bool> block{true};
    static inline std::atomic<int> calls{0};
    unsigned divisor;
    static std::unique_ptr<Engine> prepare(bool performance, unsigned divisor,
        const char*, const char*, std::string& error) {
        ++calls;
        while (block.load()) std::this_thread::yield();
        if (!performance) {
            error = "quality failed";
            return {};
        }
        return std::make_unique<Engine>(Engine{divisor});
    }
};
int main() {
    akira::lsfg_runtime::Preparation<Engine, Worker> prep;
    std::string error;
    std::unique_ptr<Engine> engine;
    auto read = [&](bool perf, unsigned d) {
        for (int i = 0; i < 2000; ++i) {
            if (prep.poll(perf, d, engine, error)) return;
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        assert(false);
    };
    assert(!prep.poll(true, 2, engine, error));
    for (int i = 0; i < 100; ++i) assert(!prep.poll(true, 4, engine, error));
    Engine::block = false;
    read(true, 4);
    assert(Engine::calls == 2 && engine && engine->divisor == 4 && error.empty());
    engine.reset();
    read(false, 2);
    assert(!engine && error == "quality failed");
    read(true, 4);
    assert(engine && error.empty());
    engine.reset();
    Worker::fail = true;
    assert(prep.poll(true, 4, engine, error) && !engine && !error.empty());
}
