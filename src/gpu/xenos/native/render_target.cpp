#include "gpu/xenos/native/render_target.h"

namespace rex::gpu::vulkan {

NativeRenderTargetManager::NativeRenderTargetManager(const gpu::vulkan::VulkanDevice* device)
    : device_(device) {}

NativeRenderTargetManager::~NativeRenderTargetManager() {}

static VkImageCreateInfo MakeImageInfo(uint32_t w, uint32_t h, VkFormat fmt, VkSampleCountFlagBits samples,
                                     VkImageUsageFlags usage) {
  VkImageCreateInfo info{};
  info.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  info.imageType = VK_IMAGE_TYPE_2D;
  info.format = fmt;
  info.extent = {w, h, 1};
  info.mipLevels = 1;
  info.arrayLayers = 1;
  info.samples = samples;
  info.tiling = VK_IMAGE_TILING_OPTIMAL;
  info.usage = usage;
  info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
  info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  return info;
}

NativeRenderTarget NativeRenderTargetManager::CreateColor(uint32_t width, uint32_t height, VkFormat format,
                                                        VkSampleCountFlagBits samples) {
  NativeRenderTarget rt;
  rt.width = width;
  rt.height = height;
  rt.format = format;
  rt.samples = samples;
  rt.is_depth = false;

  VkImageCreateInfo info = MakeImageInfo(width, height, format, samples,
                                         VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT |
                                             VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                             VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                             VK_IMAGE_USAGE_SAMPLED_BIT);
  if (!gpu::vulkan::objects::CreateDedicatedAllocationImage(
          device_, info, gpu::vulkan::objects::MemoryPurpose::kDeviceLocal, rt.image, rt.memory)) {
    return rt;
  }

  VkImageViewCreateInfo view_info{};
  view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  view_info.image = rt.image;
  view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
  view_info.format = format;
  view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
  view_info.subresourceRange.baseMipLevel = 0;
  view_info.subresourceRange.levelCount = 1;
  view_info.subresourceRange.baseArrayLayer = 0;
  view_info.subresourceRange.layerCount = 1;
  device_->GetFunctions().vkCreateImageView(device_->GetDevice(), &view_info, nullptr, &rt.view);
  return rt;
}

NativeRenderTarget NativeRenderTargetManager::CreateDepth(uint32_t width, uint32_t height, VkFormat format,
                                                        VkSampleCountFlagBits samples) {
  NativeRenderTarget rt;
  rt.width = width;
  rt.height = height;
  rt.format = format;
  rt.samples = samples;
  rt.is_depth = true;

  VkImageCreateInfo info = MakeImageInfo(width, height, format, samples,
                                         VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT |
                                             VK_IMAGE_USAGE_TRANSFER_SRC_BIT |
                                             VK_IMAGE_USAGE_TRANSFER_DST_BIT |
                                             VK_IMAGE_USAGE_SAMPLED_BIT);
  if (!gpu::vulkan::objects::CreateDedicatedAllocationImage(
          device_, info, gpu::vulkan::objects::MemoryPurpose::kDeviceLocal, rt.image, rt.memory)) {
    return rt;
  }

  VkImageViewCreateInfo view_info{};
  view_info.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  view_info.image = rt.image;
  view_info.viewType = VK_IMAGE_VIEW_TYPE_2D;
  view_info.format = format;
  view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
  view_info.subresourceRange.baseMipLevel = 0;
  view_info.subresourceRange.levelCount = 1;
  view_info.subresourceRange.baseArrayLayer = 0;
  view_info.subresourceRange.layerCount = 1;
  device_->GetFunctions().vkCreateImageView(device_->GetDevice(), &view_info, nullptr, &rt.view);

  VkImageViewCreateInfo ds_view_info = view_info;
  ds_view_info.subresourceRange.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
  device_->GetFunctions().vkCreateImageView(device_->GetDevice(), &ds_view_info, nullptr,
                                           &rt.view_depth_stencil);
  return rt;
}

void NativeRenderTargetManager::Destroy(NativeRenderTarget& rt) {
  if (!device_) return;
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();
  if (rt.view_depth_stencil != VK_NULL_HANDLE) dfn.vkDestroyImageView(dev, rt.view_depth_stencil, nullptr);
  if (rt.view != VK_NULL_HANDLE) dfn.vkDestroyImageView(dev, rt.view, nullptr);
  if (rt.image != VK_NULL_HANDLE) dfn.vkDestroyImage(dev, rt.image, nullptr);
  if (rt.memory != VK_NULL_HANDLE) dfn.vkFreeMemory(dev, rt.memory, nullptr);
  rt = NativeRenderTarget{};
}

void NativeRenderTargetManager::Resolve(const NativeRenderTarget& src, const NativeRenderTarget& dst) {
  if (!device_ || src.image == VK_NULL_HANDLE || dst.image == VK_NULL_HANDLE) return;
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  u32 gfx_family = device_->GetQueueFamilyGraphicsCompute();
  VkCommandPoolCreateInfo pool_info{};
  pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  pool_info.queueFamilyIndex = gfx_family;
  pool_info.flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT;
  VkCommandPool cmd_pool = VK_NULL_HANDLE;
  if (dfn.vkCreateCommandPool(dev, &pool_info, nullptr, &cmd_pool) != VK_SUCCESS) return;

  VkCommandBufferAllocateInfo alloc_info{};
  alloc_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  alloc_info.commandPool = cmd_pool;
  alloc_info.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
  alloc_info.commandBufferCount = 1;
  VkCommandBuffer cmd = VK_NULL_HANDLE;
  if (dfn.vkAllocateCommandBuffers(dev, &alloc_info, &cmd) != VK_SUCCESS) {
    dfn.vkDestroyCommandPool(dev, cmd_pool, nullptr);
    return;
  }

  VkCommandBufferBeginInfo begin_info{};
  begin_info.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  begin_info.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  dfn.vkBeginCommandBuffer(cmd, &begin_info);

  // Transition src to TRANSFER_SRC, dst to TRANSFER_DST.
  VkImageMemoryBarrier b1{};
  b1.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
  b1.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL; // assume
  b1.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
  b1.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b1.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
  b1.image = src.image;
  b1.subresourceRange.aspectMask = src.is_depth ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
  b1.subresourceRange.baseMipLevel = 0;
  b1.subresourceRange.levelCount = 1;
  b1.subresourceRange.baseArrayLayer = 0;
  b1.subresourceRange.layerCount = 1;
  b1.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
  b1.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
  dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
                           VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b1);

  VkImageMemoryBarrier b2 = b1;
  b2.image = dst.image;
  b2.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  b2.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
  b2.srcAccessMask = 0;
  b2.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
  dfn.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0,
                           0, nullptr, 0, nullptr, 1, &b2);

  if (src.is_depth) {
    VkImageCopy copy{};
    copy.srcSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    copy.srcSubresource.mipLevel = 0;
    copy.srcSubresource.baseArrayLayer = 0;
    copy.srcSubresource.layerCount = 1;
    copy.srcOffset = {0, 0, 0};
    copy.dstSubresource = copy.srcSubresource;
    copy.dstOffset = {0, 0, 0};
    copy.extent = {src.width, src.height, 1};
    dfn.vkCmdCopyImage(cmd, src.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst.image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
  } else {
    VkImageBlit blit{};
    blit.srcSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    blit.srcSubresource.mipLevel = 0;
    blit.srcSubresource.baseArrayLayer = 0;
    blit.srcSubresource.layerCount = 1;
    blit.srcOffsets[0] = {0, 0, 0};
    blit.srcOffsets[1] = {static_cast<int32_t>(src.width), static_cast<int32_t>(src.height), 1};
    blit.dstSubresource = blit.srcSubresource;
    blit.dstOffsets[0] = {0, 0, 0};
    blit.dstOffsets[1] = {static_cast<int32_t>(dst.width), static_cast<int32_t>(dst.height), 1};
    dfn.vkCmdBlitImage(cmd, src.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, dst.image,
                       VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit, VK_FILTER_NEAREST);
  }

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

  dfn.vkDestroyCommandPool(dev, cmd_pool, nullptr);
}

}  // namespace rex::gpu::vulkan
