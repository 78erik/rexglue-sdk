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
 * Supports mipmaps and block-compressed (BCn) formats.
 */
class NativeTextureCache {
 public:
  explicit NativeTextureCache(const gpu::vulkan::VulkanDevice* device);
  ~NativeTextureCache();

  /** Uploads pixel data (all mip levels, tightly packed) and returns a view. */
  VkImageView Upload(const void* data, std::size_t size, std::uint32_t width,
                     std::uint32_t height, VkFormat format = VK_FORMAT_R8G8B8A8_UNORM,
                     std::uint32_t mip_levels = 1);

  void Invalidate(std::uint64_t /*address_first*/, std::uint64_t /*address_last*/) {}
  void Clear();

 private:
  static bool IsBlockCompressed(VkFormat format);
  static std::uint32_t BlockSize(VkFormat format);
  static std::uint32_t MipSize(VkFormat format, std::uint32_t w, std::uint32_t h);

  const gpu::vulkan::VulkanDevice* device_;
};

}  // namespace rex::gpu::vulkan
