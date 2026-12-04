#pragma once
#include <lsfg/backend/binding.hpp>
#include <lsfg/backend/schedule.hpp>
#include <vector>
#include <cstddef>

namespace akira::lsfg_runtime {
// Contains CPU metadata only. Does not cache commands, pixels or GPU state.
class PreparedBindings {
public:
    lsfg::ErrorCode prepare(const lsfg::cache::Loaded& cache, const lsfg::backend::Plan& plan,
                           const lsfg::backend::DescriptorLayout& descriptors, unsigned cycle) {
        entries.clear();
        dispatchCount = 0;
        constexpr std::size_t budget = 4 * 1024 * 1024;
        const auto count = cache.graph.dispatches.size();
        if (!cycle || cycle > lsfg::backend::max_frame_cycle || !count
            || count > budget / sizeof(lsfg::backend::DispatchBinding) / cycle)
            return lsfg::ErrorCode::invalid_argument;
        std::vector<lsfg::backend::DispatchBinding> next(count * cycle);
        for (unsigned phase = 0; phase < cycle; ++phase)
            for (std::size_t index = 0; index < count; ++index) {
                const auto rc = lsfg::backend::bind(cache, plan, descriptors, index, phase,
                                                  next[phase * count + index]);
                if (!lsfg::succeeded(rc)) return rc;
            }
        entries = std::move(next);
        dispatchCount = count;
        return lsfg::ErrorCode::ok;
    }
    // Caller uses the same validated schedule and dispatch range as prepare().
    const lsfg::backend::DispatchBinding& at(unsigned phase, unsigned index) const noexcept {
        return entries[phase * dispatchCount + index];
    }
    std::size_t size() const noexcept { return entries.size(); }
private:
    std::vector<lsfg::backend::DispatchBinding> entries;
    std::size_t dispatchCount{};
};
}
