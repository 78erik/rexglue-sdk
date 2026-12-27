#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "gpu/xenos/host/vulkan/api.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/host/vulkan/vulkan_objects.h"
#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Native texture cache with LRU eviction by memory budget.
 */
class NativeTextureCache {
 public:
  explicit NativeTextureCache(const gpu::vulkan::VulkanDevice* device,
                              std::size_t memory_limit = 256u * 1024u * 1024u);
  ~NativeTextureCache();

  /** Uploads (or returns cached) texture and returns a view. guest_address 0 skips caching. */
  VkImageView Upload(std::uint64_t guest_address, const void* data, std::size_t size,
                     std::uint32_t width, std::uint32_t height,
                     VkFormat format = VK_FORMAT_R8G8B8A8_UNORM, std::uint32_t mip_levels = 1);

  void Invalidate(std::uint64_t address_first, std::uint64_t address_last);
  void Clear();

 private:
  struct Entry {
    VkImage image = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    std::size_t size = 0;
    std::uint64_t last_used = 0;
  };

  static bool IsBlockCompressed(VkFormat format);
  static std::uint32_t BlockSize(VkFormat format);
  static std::uint32_t MipSize(VkFormat format, std::uint32_t w, std::uint32_t h);
  void DestroyEntry(Entry& e);
  void EvictIfNeeded();

  const gpu::vulkan::VulkanDevice* device_;
  std::size_t memory_limit_;
  std::size_t memory_used_ = 0;
  std::uint64_t frame_counter_ = 0;
  std::unordered_map<std::uint64_t, Entry> cache_;
};

}  // namespace rex::gpu::vulkan
