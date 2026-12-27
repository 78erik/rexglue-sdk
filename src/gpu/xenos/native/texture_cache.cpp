#include "gpu/xenos/native/texture_cache.h"

#include <cstring>
#include <vector>

namespace rex::gpu::vulkan {

NativeTextureCache::NativeTextureCache(const gpu::vulkan::VulkanDevice* device, std::size_t memory_limit)
    : device_(device), memory_limit_(memory_limit) {}

NativeTextureCache::~NativeTextureCache() { Clear(); }

bool NativeTextureCache::IsBlockCompressed(VkFormat format) {
  return (format >= VK_FORMAT_BC1_RGB_UNORM_BLOCK && format <= VK_FORMAT_BC7_SRGB_BLOCK);
}

std::uint32_t NativeTextureCache::BlockSize(VkFormat format) {
  if (format == VK_FORMAT_BC1_RGB_UNORM_BLOCK || format == VK_FORMAT_BC1_RGB_SRGB_BLOCK ||
      format == VK_FORMAT_BC1_RGBA_UNORM_BLOCK || format == VK_FORMAT_BC1_RGBA_SRGB_BLOCK ||
      format == VK_FORMAT_BC4_UNORM_BLOCK || format == VK_FORMAT_BC4_SNORM_BLOCK) {
    return 8;
  }
  return 16;
}

std::uint32_t NativeTextureCache::MipSize(VkFormat format, std::uint32_t w, std::uint32_t h) {
  if (IsBlockCompressed(format)) {
    std::uint32_t blocks_x = (w + 3) / 4;
    std::uint32_t blocks_y = (h + 3) / 4;
    return blocks_x * blocks_y * BlockSize(format);
  }
  return w * h * 4;
}

void NativeTextureCache::DestroyEntry(Entry& e) {
  if (!device_) return;
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();
  if (e.view != VK_NULL_HANDLE) dfn.vkDestroyImageView(dev, e.view, nullptr);
  if (e.image != VK_NULL_HANDLE) dfn.vkDestroyImage(dev, e.image, nullptr);
  if (e.memory != VK_NULL_HANDLE) dfn.vkFreeMemory(dev, e.memory, nullptr);
  e = Entry{};
}

void NativeTextureCache::EvictIfNeeded() {
  while (memory_used_ > memory_limit_ && !cache_.empty()) {
    // Find LRU entry.
    auto lru = cache_.begin();
    for (auto it = cache_.begin(); it != cache_.end(); ++it) {
      if (it->second.last_used < lru->second.last_used) lru = it;
    }
    memory_used_ -= lru->second.size;
    DestroyEntry(lru->second);
    cache_.erase(lru);
  }
}

VkImageView NativeTextureCache::Upload(std::uint64_t guest_address, const void* data, std::size_t size,
                                      std::uint32_t width, std::uint32_t height, VkFormat format,
                                      std::uint32_t mip_levels) {
  if (!device_ || width == 0 || height == 0 || mip_levels == 0) {
    return VK_NULL_HANDLE;
  }

  // Cache hit.
  if (guest_address != 0) {
    auto it = cache_.find(guest_address);
    if (it != cache_.end()) {
      it->second.last_used = ++frame_counter_;
      return it->second.view;
    }
  }

  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  VkImageCreateInfo image_info{};
  image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  image_info.imageType = VK_IMAGE_TYPE_2D;
  image_info.format = format;
  image_info.extent = {width, height, 1};
  image_info.mipLevels = mip_levels;
  image_info.arrayLayers = 1;
  image_info.samples = VK_SAMPLE_COUNT_1_BIT;
  image_info.tiling = VK_IMAGE_TILING_OPTIMAL;
  image_info.usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  image_info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  image_info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

  VkImage image = VK_NULL_HANDLE;
  VkDeviceMemory image_memory = VK_NULL_HANDLE;
  if (!gpu::vulkan::objects::CreateDedicatedAllocationImage(
          device_, image_info, gpu::vulkan::objects::MemoryPurpose::kDeviceLocal, image,
          image_memory)) {
    return VK_NULL_HANDLE;
  }

  VkImageViewCreateInfo view_info{};
  view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  view_info.image = image;
  view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
  view_info.format = format;
  view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  view_info.subresourceRange.baseMipLevel = 0;
  view_info.subresourceRange.levelCount = mip_levels;
  view_info.subresourceRange.baseArrayLayer = 0;
  view_info.subresourceRange.layerCount = 1;

  VkImageView view = VK_NULL_HANDLE;
  if (dfn.vkCreateImageView(dev, &view_info, nullptr, &view) != VK_SUCCESS) {
    dfn.vkDestroyImage(dev, image, nullptr);
    dfn.vkFreeMemory(dev, image_memory, nullptr);
    return VK_NULL_HANDLE;
  }

  std::size_t approx_size = 0;
  std::uint32_t w = width, h = height;
  for (std::uint32_t i = 0; i < mip_levels; ++i) {
    approx_size += MipSize(format, w, h);
    if (w > 1) w >>= 1;
    if (h > 1) h >>= 1;
  }

  if (data && size > 0) {
    VkBuffer staging_buffer = VK_NULL_HANDLE;
    VkDeviceMemory staging_memory = VK_NULL_HANDLE;
    if (gpu::vulkan::objects::CreateDedicatedAllocationBuffer(
            device_, static_cast<VkDeviceSize>(size), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
            gpu::vulkan::objects::MemoryPurpose::kUpload, staging_buffer, staging_memory)) {
      void* mapped = nullptr;
      if (dfn.vkMapMemory(dev, staging_memory, 0, static_cast<VkDeviceSize>(size), 0, &mapped) ==
          VK_SUCCESS) {
        std::memcpy(mapped, data, size);
        dfn.vkUnmapMemory(dev, staging_memory);

        u32 gfx_family = device_->GetQueueFamilyGraphicsCompute();
        VkCommandPoolCreateInfo pool_info{};
        pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
        pool_info.queueFamilyIndex = gfx_family;
        pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
        VkCommandPool cmd_pool = VK_NULL_HANDLE;
        if (dfn.vkCreateCommandPool(dev, &pool_info, nullptr, &cmd_pool) == VK_SUCCESS) {
          VkCommandBufferAllocateInfo alloc_info{};
          alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
          alloc_info.commandPool = cmd_pool;
          alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
          alloc_info.commandBufferCount = 1;
          VkCommandBuffer cmd = VK_NULL_HANDLE;
          if (dfn.vkAllocateCommandBuffers(dev, &alloc_info, &cmd) == VK_SUCCESS) {
            VkCommandBufferBeginInfo begin_info{};
            begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
            begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
            dfn.vkBeginCommandBuffer(cmd, &begin_info);

            VkImageMemoryBarrier barrier{};
            barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
            barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
            barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            barrier.image = image;
            barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
            barrier.subresourceRange.baseMipLevel = 0;
            barrier.subresourceRange.levelCount = mip_levels;
            barrier.subresourceRange.baseArrayLayer = 0;
            barrier.subresourceRange.layerCount = 1;
            barrier.srcAccessMask = 0;
            barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                                     VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                                     &barrier);

            std::vector<VkBufferImageCopy> regions;
            regions.reserve(mip_levels);
            std::size_t offset = 0;
            std::uint32_t mw = width, mh = height;
            for (std::uint32_t i = 0; i < mip_levels; ++i) {
              VkBufferImageCopy region{};
              region.bufferOffset = offset;
              region.bufferRowLength = 0;
              region.bufferImageHeight = 0;
              region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
              region.imageSubresource.mipLevel = i;
              region.imageSubresource.baseArrayLayer = 0;
              region.imageSubresource.layerCount = 1;
              region.imageOffset = {0, 0, 0};
              region.imageExtent = {mw, mh, 1};
              regions.push_back(region);
              std::uint32_t ms = MipSize(format, mw, mh);
              offset += ms;
              if (mw > 1) mw >>= 1;
              if (mh > 1) mh >>= 1;
            }

            dfn.vkCmdCopyBufferToImage(cmd, staging_buffer, image,
                                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                       static_cast<std::uint32_t>(regions.size()), regions.data());

            barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
            barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
            barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
            dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                                     VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0,
                                     nullptr, 1, &barrier);

            dfn.vkEndCommandBuffer(cmd);

            auto queue_acq = device_->AcquireQueue(gfx_family, 0);
            VkSubmitInfo submit{};
            submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
            submit.commandBufferCount = 1;
            submit.pCommandBuffers = &cmd;
            VkFence fence = VK_NULL_HANDLE;
            VkFenceCreateInfo fence_info{};
            fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
            dfn.vkCreateFence(dev, &fence_info, nullptr, &fence);
            dfn.vkQueueSubmit(queue_acq.GetQueue(), 1, &submit, fence);
            dfn.vkWaitForFences(dev, 1, &fence, VK_TRUE, UINT64_MAX);
            dfn.vkDestroyFence(dev, fence, nullptr);
          }
          dfn.vkDestroyCommandPool(dev, cmd_pool, nullptr);
        }
      }
      dfn.vkUnmapMemory(dev, staging_memory);
    }
    dfn.vkDestroyBuffer(dev, staging_buffer, nullptr);
    dfn.vkFreeMemory(dev, staging_memory, nullptr);
  }

  // Cache entry.
  if (guest_address != 0) {
    Entry e;
    e.image = image;
    e.memory = image_memory;
    e.view = view;
    e.size = approx_size;
    e.last_used = ++frame_counter_;
    cache_[guest_address] = e;
    memory_used_ += approx_size;
    EvictIfNeeded();
  }

  return view;
}

void NativeTextureCache::Invalidate(std::uint64_t address_first, std::uint64_t address_last) {
  // Remove exact-match entries (range overlap not tracked per entry).
  auto it = cache_.begin();
  while (it != cache_.end()) {
    if (it->first >= address_first && it->first <= address_last) {
      memory_used_ -= it->second.size;
      DestroyEntry(it->second);
      it = cache_.erase(it);
    } else {
      ++it;
    }
  }
}

void NativeTextureCache::Clear() {
  for (auto& kv : cache_) {
    DestroyEntry(kv.second);
  }
  cache_.clear();
  memory_used_ = 0;
}

}  // namespace rex::gpu::vulkan
