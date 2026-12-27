#pragma once

#include <cstdint>

#include "gpu/xenos/host/vulkan/api.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/host/vulkan/vulkan_objects.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

struct NativeRenderTarget {
  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory memory = VK_NULL_HANDLE;
  VkImageView view = VK_NULL_HANDLE;
  VkImageView view_depth_stencil = VK_NULL_HANDLE;
  uint32_t width = 0;
  uint32_t height = 0;
  VkFormat format = VK_FORMAT_UNDEFINED;
  VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT;
  bool is_depth = false;
};

/**
 * Native render target manager (no EDRAM tiling). Resolve via copy/blit.
 */
class NativeRenderTargetManager {
 public:
  explicit NativeRenderTargetManager(const gpu::vulkan::VulkanDevice* device);
  ~NativeRenderTargetManager();

  NativeRenderTarget CreateColor(uint32_t width, uint32_t height, VkFormat format,
                                VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT);
  NativeRenderTarget CreateDepth(uint32_t width, uint32_t height, VkFormat format,
                                VkSampleCountFlagBits samples = VK_SAMPLE_COUNT_1_BIT);

  void Destroy(NativeRenderTarget& rt);

  /** Resolve src -> dst via blit (color) or copy (depth). */
  void Resolve(const NativeRenderTarget& src, const NativeRenderTarget& dst);

 private:
  const gpu::vulkan::VulkanDevice* device_;
};

}  // namespace rex::gpu::vulkan
