#pragma once
#include <lsfg/backend/binding.hpp>
#include <lsfg/backend/schedule.hpp>
#include <algorithm>
#include <cstdint>
#include <vector>
#include <cstddef>

namespace akira::lsfg_runtime {
// The dependency simulation starts clean after the full frame barrier. Its
// results are phase-specific but otherwise invariant for the immutable graph.
struct DispatchMetadata {
    bool barrier{};
    bool invalidateImages{};
    unsigned textureSlots{};
    unsigned storageSlots{};
};

class PreparedBindings {
public:
    lsfg::ErrorCode prepare(const lsfg::cache::Loaded& cache, const lsfg::backend::Plan& plan,
                           const lsfg::backend::DescriptorLayout& descriptors, unsigned cycle) {
        entries.clear();
        dispatchCount = 0;
        constexpr std::size_t budget = 4 * 1024 * 1024;
        const auto count = cache.graph.dispatches.size();
        if (!cycle || cycle > lsfg::backend::max_frame_cycle || !count
            || count > budget / sizeof(Entry) / cycle || descriptors.images.empty())
            return lsfg::ErrorCode::invalid_argument;
        std::vector<Entry> next(count * cycle);
        std::vector<std::uint8_t> hazards(descriptors.images.size());
        for (unsigned phase = 0; phase < cycle; ++phase) {
            std::fill(hazards.begin(), hazards.end(), 0);
            for (std::size_t index = 0; index < count; ++index) {
                auto& entry = next[phase * count + index];
                const auto rc = lsfg::backend::bind(cache, plan, descriptors, index, phase, entry.binding);
                if (!lsfg::succeeded(rc)) return rc;
                const auto& b = entry.binding;
                auto& m = entry.metadata;
                if (b.texture_count > lsfg::backend::max_texture_slots
                    || b.storage_count > lsfg::backend::max_storage_slots)
                    return lsfg::ErrorCode::invalid_argument;
                // Same dependency rules as the original recorder: sampled
                // reads after writes invalidate the image cache; any previous
                // access before a storage write waits for prior primitives.
                for (unsigned i = 0; i < b.texture_count; ++i) {
                    const auto& t = b.textures[i];
                    if (t.image >= hazards.size() || t.slot >= lsfg::backend::max_texture_slots)
                        return lsfg::ErrorCode::invalid_argument;
                    if (hazards[t.image] & 2) m.barrier = m.invalidateImages = true;
                    m.textureSlots = std::max(m.textureSlots, unsigned(t.slot) + 1);
                }
                for (unsigned i = 0; i < b.storage_count; ++i) {
                    const auto& t = b.storages[i];
                    if (t.image >= hazards.size() || t.slot >= lsfg::backend::max_storage_slots)
                        return lsfg::ErrorCode::invalid_argument;
                    if (hazards[t.image]) m.barrier = true;
                    m.storageSlots = std::max(m.storageSlots, unsigned(t.slot) + 1);
                }
                if (m.barrier) std::fill(hazards.begin(), hazards.end(), 0);
                for (unsigned i = 0; i < b.texture_count; ++i) hazards[b.textures[i].image] |= 1;
                for (unsigned i = 0; i < b.storage_count; ++i) hazards[b.storages[i].image] |= 2;
            }
        }
        entries = std::move(next);
        dispatchCount = count;
        return lsfg::ErrorCode::ok;
    }
    // The recorder walks the same validated schedule and dispatch range.
    const lsfg::backend::DispatchBinding& at(unsigned phase, unsigned index) const noexcept {
        return entries[phase * dispatchCount + index].binding;
    }
    const DispatchMetadata& metadata(unsigned phase, unsigned index) const noexcept {
        return entries[phase * dispatchCount + index].metadata;
    }
    std::size_t size() const noexcept { return entries.size(); }
private:
    struct Entry {
        lsfg::backend::DispatchBinding binding{};
        DispatchMetadata metadata{};
    };
    std::vector<Entry> entries;
    std::size_t dispatchCount{};
};
}
