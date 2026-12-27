#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>
#include <functional>

#include "gpu/xenos/host/vulkan/api.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Description of a native graphics pipeline derived from Xenos state.
 */
struct NativePipelineState {
  VkShaderModule vertex_shader = VK_NULL_HANDLE;
  VkShaderModule pixel_shader = VK_NULL_HANDLE;

  VkViewport viewport{};
  VkRect2D scissor{};

  VkPipelineRasterizationStateCreateInfo rasterizer{};
  VkPipelineMultisampleStateCreateInfo multisample{};
  VkPipelineDepthStencilStateCreateInfo depth_stencil{};
  VkPipelineColorBlendStateCreateInfo color_blend{};
  std::vector<VkPipelineColorBlendAttachmentState> blend_attachments;

  VkFormat color_format = VK_FORMAT_R8G8B8A8_UNORM;
  VkFormat depth_format = VK_FORMAT_D32_SFLOAT_S8_UINT;
  VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;

  bool operator==(const NativePipelineState& o) const {
    return vertex_shader == o.vertex_shader && pixel_shader == o.pixel_shader &&
           viewport.x == o.viewport.x && viewport.y == o.viewport.y &&
           viewport.width == o.viewport.width && viewport.height == o.viewport.height &&
           scissor.offset.x == o.scissor.offset.x && scissor.offset.y == o.scissor.offset.y &&
           scissor.extent.width == o.scissor.extent.width &&
           scissor.extent.height == o.scissor.extent.height &&
           color_format == o.color_format && depth_format == o.depth_format &&
           samples == o.samples;
  }
};

struct NativePipelineStateHash {
  std::size_t operator()(const NativePipelineState& s) const {
    std::size_t h = std::hash<void*>{}(s.vertex_shader);
    h ^= std::hash<void*>{}(s.pixel_shader) + 0x9e3779b9 + (h << 6) + (h >> 2);
    h ^= std::hash<float>{}(s.viewport.width) + 0x9e3779b9 + (h << 6) + (h >> 2);
    h ^= std::hash<uint32_t>{}(s.color_format) + 0x9e3779b9 + (h << 6) + (h >> 2);
    h ^= std::hash<uint32_t>{}(s.samples) + 0x9e3779b9 + (h << 6) + (h >> 2);
    return h;
  }
};

/**
 * Cache of VkPipeline objects built from NativePipelineState.
 */
class NativePipelineCache {
 public:
  explicit NativePipelineCache(const gpu::vulkan::VulkanDevice* device);
  ~NativePipelineCache();

  /** Returns a cached or newly created pipeline. Returns null on failure. */
  VkPipeline GetOrCreate(const NativePipelineState& state);

  void Clear();

 private:
  const gpu::vulkan::VulkanDevice* device_;
  std::unordered_map<NativePipelineState, VkPipeline, NativePipelineStateHash> pipelines_;
};

}  // namespace rex::gpu::vulkan
