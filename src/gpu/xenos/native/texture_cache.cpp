#include "gpu/xenos/native/texture_cache.h"

namespace rex::gpu::vulkan {

NativeTextureCache::NativeTextureCache(const VulkanDevice* device) : device_(device) { (void)device_; }

NativeTextureCache::~NativeTextureCache() { Clear(); }

VkImageView NativeTextureCache::GetOrCreate(std::uint64_t /*guest_address*/, std::uint32_t /*width*/,
                                           std::uint32_t /*height*/) {
  // Not implemented yet: returns null (caller falls back).
  return VK_NULL_HANDLE;
}

void NativeTextureCache::Invalidate(std::uint64_t /*address_first*/, std::uint64_t /*address_last*/) {}

void NativeTextureCache::Clear() {}

}  // namespace rex::gpu::vulkan
