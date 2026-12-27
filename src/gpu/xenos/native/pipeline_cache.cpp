#include "gpu/xenos/native/pipeline_cache.h"

namespace rex::gpu::vulkan {

NativePipelineCache::NativePipelineCache(const gpu::vulkan::VulkanDevice* device) : device_(device) {}

NativePipelineCache::~NativePipelineCache() { Clear(); }

VkPipeline NativePipelineCache::GetOrCreate(const NativePipelineState& state) {
  auto it = pipelines_.find(state);
  if (it != pipelines_.end()) {
    return it->second;
  }
  // Full PSO creation (render pass, layout, shader stages) is pending.
  // State mapping (blend, depth, stencil, rasterizer, viewport, scissor) is
  // captured in NativePipelineState; creation will consume it once the render
  // pass and pipeline layout are available.
  return VK_NULL_HANDLE;
}

void NativePipelineCache::Clear() {
  if (device_) {
    const auto& dfn = device_->GetFunctions();
    const VkDevice dev = device_->GetDevice();
    for (auto& kv : pipelines_) {
      if (kv.second != VK_NULL_HANDLE) {
        dfn.vkDestroyPipeline(dev, kv.second, nullptr);
      }
    }
  }
  pipelines_.clear();
}

}  // namespace rex::gpu::vulkan
