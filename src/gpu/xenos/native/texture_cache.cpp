#include "gpu/xenos/native/texture_cache.h"

#include <cstring>

namespace rex::gpu::vulkan {

NativeTextureCache::NativeTextureCache(const gpu::vulkan::VulkanDevice* device) : device_(device) {}

NativeTextureCache::~NativeTextureCache() { Clear(); }

VkImageView NativeTextureCache::Upload(const void* data, std::size_t size, std::uint32_t width,
                                      std::uint32_t height, VkFormat format) {
  if (!device_ || width == 0 || height == 0) {
    return VK_NULL_HANDLE;
  }
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  // Create image.
  VkImageCreateInfo image_info{};
  image_info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  image_info.imageType = VK_IMAGE_TYPE_2D;
  image_info.format = format;
  image_info.extent = {width, height, 1};
  image_info.mipLevels = 1;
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

  // Create image view.
  VkImageViewCreateInfo view_info{};
  view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  view_info.image = image;
  view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
  view_info.format = format;
  view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  view_info.subresourceRange.baseMipLevel = 0;
  view_info.subresourceRange.levelCount = 1;
  view_info.subresourceRange.baseArrayLayer = 0;
  view_info.subresourceRange.layerCount = 1;

  VkImageView view = VK_NULL_HANDLE;
  if (dfn.vkCreateImageView(dev, &view_info, nullptr, &view) != VK_SUCCESS) {
    dfn.vkDestroyImage(dev, image, nullptr);
    dfn.vkFreeMemory(dev, image_memory, nullptr);
    return VK_NULL_HANDLE;
  }

  // If no data, skip upload (image stays in undefined layout -> transition to shader read).
  if (!data || size == 0) {
    // Transition to SHADER_READ_ONLY_OPTIMAL.
    // (Minimal: leave as-is; caller handles layout. For skeleton, skip.)
    return view;
  }

  // Staging buffer.
  VkBuffer staging_buffer = VK_NULL_HANDLE;
  VkDeviceMemory staging_memory = VK_NULL_HANDLE;
  if (!gpu::vulkan::objects::CreateDedicatedAllocationBuffer(
          device_, static_cast<VkDeviceSize>(size), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
          gpu::vulkan::objects::MemoryPurpose::kUpload, staging_buffer, staging_memory)) {
    dfn.vkDestroyImageView(dev, view, nullptr);
    dfn.vkDestroyImage(dev, image, nullptr);
    dfn.vkFreeMemory(dev, image_memory, nullptr);
    return VK_NULL_HANDLE;
  }

  // Map and copy.
  void* mapped = nullptr;
  if (dfn.vkMapMemory(dev, staging_memory, 0, static_cast<VkDeviceSize>(size), 0, &mapped) !=
      VK_SUCCESS) {
    dfn.vkDestroyBuffer(dev, staging_buffer, nullptr);
    dfn.vkFreeMemory(dev, staging_memory, nullptr);
    dfn.vkDestroyImageView(dev, view, nullptr);
    dfn.vkDestroyImage(dev, image, nullptr);
    dfn.vkFreeMemory(dev, image_memory, nullptr);
    return VK_NULL_HANDLE;
  }
  std::memcpy(mapped, data, size);
  dfn.vkUnmapMemory(dev, staging_memory);

  // One-shot command buffer.
  u32 gfx_family = device_->GetQueueFamilyGraphicsCompute();
  VkCommandPoolCreateInfo pool_info{};
  pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  pool_info.queueFamilyIndex = gfx_family;
  pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
  VkCommandPool cmd_pool = VK_NULL_HANDLE;
  if (dfn.vkCreateCommandPool(dev, &pool_info, nullptr, &cmd_pool) != VK_SUCCESS) {
    dfn.vkDestroyBuffer(dev, staging_buffer, nullptr);
    dfn.vkFreeMemory(dev, staging_memory, nullptr);
    dfn.vkDestroyImageView(dev, view, nullptr);
    dfn.vkDestroyImage(dev, image, nullptr);
    dfn.vkFreeMemory(dev, image_memory, nullptr);
    return VK_NULL_HANDLE;
  }

  VkCommandBufferAllocateInfo alloc_info{};
  alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  alloc_info.commandPool = cmd_pool;
  alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  alloc_info.commandBufferCount = 1;
  VkCommandBuffer cmd = VK_NULL_HANDLE;
  if (dfn.vkAllocateCommandBuffers(dev, &alloc_info, &cmd) != VK_SUCCESS) {
    dfn.vkDestroyCommandPool(dev, cmd_pool, nullptr);
    dfn.vkDestroyBuffer(dev, staging_buffer, nullptr);
    dfn.vkFreeMemory(dev, staging_memory, nullptr);
    dfn.vkDestroyImageView(dev, view, nullptr);
    dfn.vkDestroyImage(dev, image, nullptr);
    dfn.vkFreeMemory(dev, image_memory, nullptr);
    return VK_NULL_HANDLE;
  }

  VkCommandBufferBeginInfo begin_info{};
  begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  dfn.vkBeginCommandBuffer(cmd, &begin_info);

  // Transition UNDEFINED -> TRANSFER_DST_OPTIMAL.
  VkImageMemoryBarrier barrier{};
  barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
  barrier.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  barrier.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  barrier.image = image;
  barrier.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  barrier.subresourceRange.baseMipLevel = 0;
  barrier.subresourceRange.levelCount = 1;
  barrier.subresourceRange.baseArrayLayer = 0;
  barrier.subresourceRange.layerCount = 1;
  barrier.srcAccessMask = 0;
  barrier.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                           VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                           &barrier);

  // Copy.
  VkBufferImageCopy region{};
  region.bufferOffset = 0;
  region.bufferRowLength = 0;
  region.bufferImageHeight = 0;
  region.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  region.imageSubresource.mipLevel = 0;
  region.imageSubresource.baseArrayLayer = 0;
  region.imageSubresource.layerCount = 1;
  region.imageOffset = {0, 0, 0};
  region.imageExtent = {width, height, 1};
  dfn.vkCmdCopyBufferToImage(cmd, staging_buffer, image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1,
                             &region);

  // Transition TRANSFER_DST_OPTIMAL -> SHADER_READ_ONLY_OPTIMAL.
  barrier.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
  barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
  dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT,
                           VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1,
                           &barrier);

  dfn.vkEndCommandBuffer(cmd);

  // Submit.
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

  // Cleanup staging.
  dfn.vkDestroyCommandPool(dev, cmd_pool, nullptr);
  dfn.vkDestroyBuffer(dev, staging_buffer, nullptr);
  dfn.vkFreeMemory(dev, staging_memory, nullptr);

  return view;
}

void NativeTextureCache::Clear() {}

}  // namespace rex::gpu::vulkan
