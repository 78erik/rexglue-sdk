#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "gpu/xenos/host/vulkan/api.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Native texture cache: maps guest texture addresses to host VkImage views.
 * Reuses the SDK's texture invalidation logic at a higher level (no EDRAM tiling).
 */
class NativeTextureCache {
 public:
  explicit NativeTextureCache(const VulkanDevice* device);
  ~NativeTextureCache();

  /** Returns a cached or newly uploaded texture view for a guest address. */
  VkImageView GetOrCreate(std::uint64_t guest_address, std::uint32_t width, std::uint32_t height);

  /** Invalidates cached textures overlapping a guest address range. */
  void Invalidate(std::uint64_t address_first, std::uint64_t address_last);

  void Clear();

 private:
  const VulkanDevice* device_;
};

}  // namespace rex::gpu::vulkan
