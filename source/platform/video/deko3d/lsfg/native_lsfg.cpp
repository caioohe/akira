/* SPDX-License-Identifier: GPL-3.0-or-later
 * Runtime adapted from DraSticDS_nx (NaGaa95) and Cemu/NetherSX2's Deko3D LSFG
 * implementation. Copyright 2026 Dolphin Emulator Project and
 * PalindromicBreadLoaf (palindromicbreadloaf@tuta.com).
 */
#include "native_lsfg.h"
#include "prepared_bindings.hpp"
#include "preparation.hpp"
#include <switch.h>
#include <deko3d.hpp>
#include <lsfg/backend/binding.hpp>
#include <lsfg/backend/cache_load.hpp>
#include <lsfg/backend/schedule.hpp>
#include <lsfg/common/dksh.hpp>
#include <lsfg/common/prepare.hpp>
#include <lsfg/common/version.hpp>
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <vector>

namespace backend = lsfg::backend;
namespace graph = lsfg::graph;
namespace {
constexpr uint64_t kBudget = 192ull * 1024 * 1024;
constexpr unsigned kScratch = 65536;
constexpr unsigned kCpuGpu = DkMemBlockFlags_CpuUncached | DkMemBlockFlags_GpuCached;
DkImageFormat format(graph::Format f) {
  switch (f) {
    case graph::Format::rgba8: return DkImageFormat_RGBA8_Unorm;
    case graph::Format::r8: return DkImageFormat_R8_Unorm;
    case graph::Format::rgba16f: return DkImageFormat_RGBA16_Float;
  }
  return DkImageFormat_None;
}
bool status(lsfg::ErrorCode code, const char *operation, std::string &error) {
  if (lsfg::succeeded(code)) return true;
  error = std::string("LSFG Deko3D: ") + operation + " (";
  error += lsfg::error_name(code); error += ")";
  return false;
}
}

struct NativeLsfg::State {
  DkDevice device{};
  graph::Config config;
  lsfg::cache::Loaded cache;
  backend::Schedule schedule;
  backend::Plan plan;
  backend::DescriptorLayout descriptors;
  akira::lsfg_runtime::PreparedBindings prepared_bindings;
  dk::UniqueMemBlock code_memory, image_memory, descriptor_memory, uniform_memory;
  dk::UniqueMemBlock hud_descriptors;
  std::vector<DkShader> shaders;
  std::vector<dk::Image> images;
  unsigned phase{}, warmup{}, generated_index{UINT32_MAX};

  dk::UniqueMemBlock allocate(uint64_t size, unsigned flags) {
    size = (size + DK_MEMBLOCK_ALIGNMENT - 1) & ~(uint64_t(DK_MEMBLOCK_ALIGNMENT) - 1);
    if (!size || size > backend::max_memory_block_bytes) return {};
    return dk::MemBlockMaker{device, uint32_t(size)}.setFlags(flags).create();
  }
  bool prepare(const char *dll_path, const char *root, std::string &error) {
    std::ifstream file(dll_path, std::ios::binary | std::ios::ate);
    const auto size = file ? file.tellg() : std::streampos(-1);
    if (size <= 0 || size > 128 * 1024 * 1024) {
      error = "LSFG Deko3D: Lossless.dll could not be read"; return false;
    }
    std::vector<uint8_t> dll(static_cast<size_t>(size));
    file.seekg(0);
    if (!file.read(reinterpret_cast<char *>(dll.data()), dll.size())) {
      error = "LSFG Deko3D: Lossless.dll is incomplete"; return false;
    }
    lsfg::prepare::Options options;
    options.graph = config;
    const auto key = lsfg::cache::cache_key({dll, lsfg::cache::extractor_version,
        lsfg::version::spirv_cross_revision, lsfg::version::uam_revision,
        options.translation.glsl_version,
        lsfg::cache::pack_options(lsfg::cache::Precision::high, options.graph),
        lsfg::cache::backend_abi_version});
    const std::string directory = lsfg::cache::directory_for(root, key);
    if (!lsfg::succeeded(lsfg::cache::read(directory, cache))) {
      std::printf("LSFG Deko3D: preparing native shader cache\n");
      lsfg::prepare::Result result;
      if (!status(lsfg::prepare::run(dll, options, result), "shader preparation failed", error) ||
          !status(lsfg::cache::write(directory, result.contents), "cache write failed", error) ||
          !status(lsfg::cache::read(directory, cache), "cache verification failed", error)) return false;
      if (!lsfg::cache::same_modules(cache, result.contents)) {
        error = "LSFG Deko3D: cache contents did not verify"; return false;
      }
    }
    if (!status(graph::build(config, cache.graph), "graph configuration failed", error)) return false;
    lsfg::cache::describe(cache.header, cache.graph);
    return status(backend::schedule(cache.graph, schedule), "schedule failed", error);
  }
  bool load_shaders(std::string &error) {
    backend::Arena arena;
    std::vector<uint32_t> offsets;
    for (const auto &pass : cache.passes) {
      lsfg::dksh::ComputeProgram program;
      if (!status(lsfg::dksh::validate(pass.dksh, program), "invalid compute shader", error)) return false;
      lsfg::dksh::FileHeader header;
      std::memcpy(&header, pass.dksh.data(), sizeof(header));
      offsets.push_back(arena.place(header.code_size + DK_SHADER_CODE_UNUSABLE_SIZE, DK_SHADER_CODE_ALIGNMENT));
    }
    if (arena.overflowed()) { error = "LSFG Deko3D: shader code exceeds the address range"; return false; }
    code_memory = allocate(arena.block_size(), kCpuGpu | DkMemBlockFlags_Code);
    if (!code_memory) { error = "LSFG Deko3D: shader allocation failed"; return false; }
    shaders.resize(cache.passes.size());
    for (unsigned i = 0; i < shaders.size(); i++) {
      const auto &pass = cache.passes[i];
      lsfg::dksh::FileHeader header;
      std::memcpy(&header, pass.dksh.data(), sizeof(header));
      std::memcpy(static_cast<uint8_t *>(code_memory.getCpuAddr()) + offsets[i],
          pass.dksh.data() + header.control_size, header.code_size);
      DkShaderMaker maker; dkShaderMakerDefaults(&maker, code_memory, offsets[i]);
      maker.control = pass.dksh.data();
      dkShaderInitialize(&shaders[i], &maker);
      if (!dkShaderIsValid(&shaders[i]) || dkShaderGetStage(&shaders[i]) != DkStage_Compute) {
        error = "LSFG Deko3D: compute shader initialization failed"; return false;
      }
    }
    return true;
  }
  bool allocate_images(unsigned width, unsigned height, std::string &error) {
    const backend::Request request{.config = config, .precision = lsfg::cache::Precision::high,
        .output = {width, height}, .memory_budget_bytes = kBudget};
    backend::Rejection why;
    if (!backend::accept(cache, request, plan, why)) {
      error = "LSFG Deko3D: "; error += why.reason;
      error += ". Try Quarter flow resolution / Performance mode."; return false;
    }
    if (plan.max_scratch_bytes_per_warp > kScratch) {
      error = "LSFG Deko3D: compute scratch exceeds the queue capacity"; return false;
    }
    if (!status(backend::describe(cache.graph, descriptors), "descriptor layout failed", error)) return false;
    std::vector<dk::ImageLayout> layouts(plan.images.size());
    std::vector<uint32_t> offsets;
    backend::Arena arena;
    for (unsigned i = 0; i < plan.images.size(); i++) {
      const auto &p = plan.images[i];
      unsigned flags = DkImageFlags_UsageLoadStore;
      if (p.role == graph::ImageRole::history) flags |= DkImageFlags_UsageRender | DkImageFlags_Usage2DEngine;
      if (p.role == graph::ImageRole::generated) {
        flags |= DkImageFlags_Usage2DEngine;
        if (generated_index == UINT32_MAX) generated_index = i;
      }
      dk::ImageLayoutMaker{device}.setFormat(format(p.format)).setFlags(flags)
          .setDimensions(p.extent.width, p.extent.height).initialize(layouts[i]);
      offsets.push_back(arena.place(layouts[i].getSize(), layouts[i].getAlignment()));
    }
    if (arena.overflowed() || arena.block_size() > kBudget || generated_index == UINT32_MAX) {
      error = "LSFG Deko3D: image pool exceeds the 192 MiB budget"; return false;
    }
    image_memory = allocate(arena.block_size(), DkMemBlockFlags_GpuCached |
        DkMemBlockFlags_Image | DkMemBlockFlags_ZeroFillInit);
    descriptor_memory = allocate(uint64_t(descriptors.image_descriptors + backend::sampler_descriptor_count) * sizeof(DkImageDescriptor), kCpuGpu);
    if (plan.uniform_buffers) uniform_memory = allocate(uint64_t(plan.uniform_buffers) * backend::uniform_buffer_stride, kCpuGpu);
    if (!image_memory || !descriptor_memory || (plan.uniform_buffers && !uniform_memory)) {
      error = "LSFG Deko3D: image / descriptor allocation failed"; return false;
    }
    images.resize(plan.images.size());
    auto *table = static_cast<DkImageDescriptor *>(descriptor_memory.getCpuAddr());
    for (unsigned i = 0; i < images.size(); i++) {
      images[i].initialize(layouts[i], image_memory, offsets[i]);
      const auto &d = descriptors.images[i];
      DkImageView view; dkImageViewDefaults(&view, &images[i]);
      if (d.sampled != backend::no_descriptor) dkImageDescriptorInitialize(&table[d.sampled], &view, false, false);
      if (d.storage != backend::no_descriptor) dkImageDescriptorInitialize(&table[d.storage], &view, true, false);
    }
    auto *samplers = reinterpret_cast<DkSamplerDescriptor *>(table + descriptors.image_descriptors);
    for (unsigned i = 0; i < backend::sampler_descriptor_count; i++) {
      DkSampler sampler; dkSamplerDefaults(&sampler);
      sampler.minFilter = sampler.magFilter = DkFilter_Linear;
      sampler.mipFilter = DkMipFilter_Linear;
      const bool edge = i == unsigned(graph::Sampler::edge) || i == backend::introduced_sampler;
      for (auto &wrap : sampler.wrapMode) wrap = edge ? DkWrapMode_ClampToEdge : DkWrapMode_ClampToBorder;
      if (i == unsigned(graph::Sampler::border_white)) for (auto &c : sampler.borderColor) c.value_f = 1.f;
      dkSamplerDescriptorInitialize(&samplers[i], &sampler);
    }
    for (unsigned i = 0; i < plan.uniform_buffers; i++) {
      const auto constants = graph::constant_buffer(i, config);
      std::memcpy(static_cast<uint8_t *>(uniform_memory.getCpuAddr()) + i * backend::uniform_buffer_stride,
          &constants, sizeof(constants));
    }
    if (!status(prepared_bindings.prepare(cache, plan, descriptors, schedule.cycle),
                "binding preparation failed", error)) return false;
    std::printf("LSFG Deko3D: %ux%u, %u passes, %u images, %u MiB image pool\n",
        width, height, unsigned(shaders.size()), unsigned(images.size()), arena.block_size() / (1024 * 1024));
    return true;
  }
  void dispatch(DkCmdBuf cmd, unsigned index) {
    const auto &b = prepared_bindings.at(phase, index);
    const auto &m = prepared_bindings.metadata(phase, index);
    if (m.barrier)
      dkCmdBufBarrier(cmd, DkBarrier_Primitives, m.invalidateImages ? DkInvalidateFlags_Image : 0);
    std::array<DkResHandle, backend::max_texture_slots> textures{};
    std::array<DkResHandle, backend::max_storage_slots> storages{};
    for (unsigned i = 0; i < b.texture_count; i++) {
      const auto &t = b.textures[i];
      textures[t.slot] = dkMakeTextureHandle(t.descriptor, t.sampler);
    }
    for (unsigned i = 0; i < b.storage_count; i++) {
      const auto &t = b.storages[i];
      storages[t.slot] = dkMakeImageHandle(t.descriptor);
    }
    const DkShader *shader = &shaders[b.pass];
    dkCmdBufBindShaders(cmd, DkStageFlag_Compute, &shader, 1);
    if (m.textureSlots) dkCmdBufBindTextures(cmd, DkStage_Compute, 0, textures.data(), m.textureSlots);
    if (m.storageSlots) dkCmdBufBindImages(cmd, DkStage_Compute, 0, storages.data(), m.storageSlots);
    if (b.uniform_slot != backend::no_slot) {
      const DkBufExtents uniform{uniform_memory.getGpuAddr() + b.uniform_buffer * backend::uniform_buffer_stride,
                                backend::uniform_buffer_stride};
      dkCmdBufBindUniformBuffers(cmd, DkStage_Compute, b.uniform_slot, &uniform, 1);
    }
    dkCmdBufDispatchCompute(cmd, b.groups_x, b.groups_y, 1);
  }
};

NativeLsfg::NativeLsfg(std::unique_ptr<State> state) : state_(std::move(state)) {}
NativeLsfg::~NativeLsfg() = default;
namespace {
struct ShaderWorker {
  Thread thread{};
  bool start(void (*run)(void*), void* job) {
    // SPIRV-Cross and UAM need more stack than a small media worker.
    if (R_FAILED(threadCreate(&thread, run, job, nullptr, 4 * 1024 * 1024, 0x30, -2))) return false;
    if (R_SUCCEEDED(threadStart(&thread))) return true;
    threadClose(&thread);
    return false;
  }
  void join() {
    threadWaitForExit(&thread);
    threadClose(&thread);
  }
};
}
bool NativeLsfg::poll(bool performance, unsigned divisor, std::unique_ptr<NativeLsfg>& result, std::string& error) {
  static akira::lsfg_runtime::Preparation<NativeLsfg, ShaderWorker> preparation;
  return preparation.poll(performance, divisor, result, error);
}

std::unique_ptr<NativeLsfg> NativeLsfg::prepare(bool performance, unsigned denominator,
    const char *dll, const char *root, std::string &error) {
  try {
    auto s = std::make_unique<State>();
    s->config.performance = performance;
    s->config.generated_frames = 1;
    s->config.flow_denominator = denominator == 2 ? 2 : 4;
    if (!s->prepare(dll, root, error)) return {};
    return std::unique_ptr<NativeLsfg>(new NativeLsfg(std::move(s)));
  } catch (const std::exception &e) {
    error = std::string("LSFG Deko3D: ") + e.what();
    return {};
  }
}

bool NativeLsfg::initializeGpu(DkDevice device, unsigned width, unsigned height,
    std::string &error) {
  try {
    state_->device = device;
    return state_->load_shaders(error) && state_->allocate_images(width, height, error);
  } catch (const std::exception &e) {
    error = std::string("LSFG Deko3D: ") + e.what();
    return false;
  }
}

const dk::Image *NativeLsfg::input() const {
  return &state_->images[state_->phase % graph::history_image_count];
}
// Bind separate sampled descriptors even if the LSFG graph never samples its
// generated image itself. Reuse the two real history images; allocate no frame.
bool NativeLsfg::initializeHudProtection() {
  auto &s = *state_;
  static_assert(graph::history_image_count == 2);
  if (s.images.size() <= s.generated_index || s.generated_index < graph::history_image_count)
    return false;
  constexpr unsigned count = 3;
  s.hud_descriptors = s.allocate(count * sizeof(DkImageDescriptor) + sizeof(DkSamplerDescriptor), kCpuGpu);
  if (!s.hud_descriptors) return false;
  auto *table = static_cast<DkImageDescriptor *>(s.hud_descriptors.getCpuAddr());
  const unsigned indices[] = {0, 1, s.generated_index};
  for (unsigned i = 0; i < count; ++i) {
    DkImageView view; dkImageViewDefaults(&view, &s.images[indices[i]]);
    dkImageDescriptorInitialize(&table[i], &view, false, false);
  }
  auto *sampler_desc = reinterpret_cast<DkSamplerDescriptor *>(table + count);
  DkSampler sampler; dkSamplerDefaults(&sampler);
  sampler.minFilter = sampler.magFilter = DkFilter_Linear;
  for (auto &wrap : sampler.wrapMode) wrap = DkWrapMode_ClampToEdge;
  dkSamplerDescriptorInitialize(sampler_desc, &sampler);
  return true;
}
bool NativeLsfg::bindHudTextures(DkCmdBuf cmd, const dk::Image *original) {
  auto &s = *state_;
  if (!s.hud_descriptors) return false;
  const unsigned current = original == &s.images[0] ? 0 : original == &s.images[1] ? 1 : 2;
  if (current >= 2) return false;
  constexpr unsigned count = 3;
  dkCmdBufBindImageDescriptorSet(cmd, s.hud_descriptors.getGpuAddr(), count);
  dkCmdBufBindSamplerDescriptorSet(cmd, s.hud_descriptors.getGpuAddr() + count * sizeof(DkImageDescriptor), 1);
  dkCmdBufBarrier(cmd, DkBarrier_None, DkInvalidateFlags_Descriptors);
  const DkResHandle textures[] = {dkMakeTextureHandle(current, 0), dkMakeTextureHandle(1 - current, 0),
                                  dkMakeTextureHandle(2, 0)};
  dkCmdBufBindTextures(cmd, DkStage_Fragment, 0, textures, count);
  return true;
}
void NativeLsfg::reset() { state_->warmup = 0; }
bool NativeLsfg::record(DkCmdBuf cmd, bool interpolate, const dk::Image *&generated,
    const dk::Image *&original, std::string &error) {
  static_cast<void>(error);
  auto &s = *state_; generated = nullptr; original = input();
  /* The game is rendered straight into this phase's history image. Order its
   * color writes before sampling, including descriptor and uniform visibility. */
  dkCmdBufBarrier(cmd, DkBarrier_Full,
      DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors | DkInvalidateFlags_Shader);
  dkCmdBufBindImageDescriptorSet(cmd, s.descriptor_memory.getGpuAddr(), s.descriptors.image_descriptors);
  dkCmdBufBindSamplerDescriptorSet(cmd, s.descriptor_memory.getGpuAddr() +
      s.descriptors.image_descriptors * sizeof(DkImageDescriptor), backend::sampler_descriptor_count);
  // Only the prepass updates temporal history. Skip synthesis when the
  // result cannot be presented, but keep history, barriers and phase intact.
  const bool synthesize = interpolate && s.warmup >= s.schedule.warmup_frames;
  for (unsigned i = 0; i < s.cache.graph.dispatches.size(); i++) {
    if (!synthesize && s.cache.graph.dispatches[i].stage != graph::prepass_stage) continue;
    s.dispatch(cmd, i);
  }
  dkCmdBufBarrier(cmd, DkBarrier_Full, DkInvalidateFlags_Image | DkInvalidateFlags_Descriptors);
  if (s.warmup < s.schedule.warmup_frames) s.warmup++;
  if (synthesize) generated = &s.images[s.generated_index];
  s.phase = (s.phase + 1) % s.schedule.cycle;
  return true;
}
