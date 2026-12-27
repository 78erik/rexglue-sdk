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
           viewport.width == o.viewport.width && viewport.height == o.viewport.height &&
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
    h ^= std::hash<uint32_t>{}(s.color_format) + 0x9e3779b9 + (h << 6) + (h >> 2);
    h ^= std::hash<uint32_t>{}(s.samples) + 0x9e3779b9 + (h << 6) + (h >> 2);
    return h;
  }
};

class NativePipelineCache {
 public:
  explicit NativePipelineCache(const gpu::vulkan::VulkanDevice* device);
  ~NativePipelineCache();

  VkPipeline GetOrCreate(const NativePipelineState& state);
  void Clear();

 private:
  VkRenderPass GetOrCreateRenderPass(VkFormat color_format, VkFormat depth_format,
                                    VkSampleCountFlagBits samples);
  VkPipelineLayout GetOrCreateLayout();

  const gpu::vulkan::VulkanDevice* device_;
  VkPipelineLayout layout_ = VK_NULL_HANDLE;
  std::unordered_map<uint64_t, VkRenderPass> render_passes_;
  std::unordered_map<NativePipelineState, VkPipeline, NativePipelineStateHash> pipelines_;
};

}  // namespace rex::gpu::vulkan
