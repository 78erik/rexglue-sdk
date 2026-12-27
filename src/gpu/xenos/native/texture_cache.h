#pragma once

#include <cstddef>
#include <cstdint>

#include "gpu/xenos/host/vulkan/api.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/host/vulkan/vulkan_objects.h"
#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Native texture cache: uploads guest texture data to host VkImage via staging buffer.
 */
class NativeTextureCache {
 public:
  explicit NativeTextureCache(const gpu::vulkan::VulkanDevice* device);
  ~NativeTextureCache();

  /** Uploads pixel data and returns a view. Returns null on failure. */
  VkImageView Upload(const void* data, std::size_t size, std::uint32_t width,
                     std::uint32_t height, VkFormat format = VK_FORMAT_R8G8B8A8_UNORM);

  void Invalidate(std::uint64_t /*address_first*/, std::uint64_t /*address_last*/) {}
  void Clear();

 private:
  const gpu::vulkan::VulkanDevice* device_;
};

}  // namespace rex::gpu::vulkan
