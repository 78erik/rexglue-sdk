#include "gpu/xenos/native/command_buffer.h"

namespace rex::gpu::vulkan {

NativeCommandBuffer::NativeCommandBuffer(const gpu::vulkan::VulkanDevice* device)
    : device_(device),
      shaders_(device),
      textures_(device),
      render_targets_(device),
      pipelines_(device) {}

NativeCommandBuffer::~NativeCommandBuffer() {
  if (!device_) return;
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();
  if (fence_ != VK_NULL_HANDLE) dfn.vkDestroyFence(dev, fence_, nullptr);
  if (cmd_pool_ != VK_NULL_HANDLE) dfn.vkDestroyCommandPool(dev, cmd_pool_, nullptr);
}

void NativeCommandBuffer::BeginFrame() {
  if (!device_) return;
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  if (cmd_pool_ == VK_NULL_HANDLE) {
    VkCommandPoolCreateInfo pool_info{};
    pool_info.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    pool_info.queueFamilyIndex = device_->GetQueueFamilyGraphicsCompute();
    pool_info.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    dfn.vkCreateCommandPool(dev, &pool_info, nullptr, &cmd_pool_);
  }

  if (cmd_ == VK_NULL_HANDLE) {
    VkCommandBufferAllocateInfo alloc{};
    alloc.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    alloc.commandPool = cmd_pool_;
    alloc.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    alloc.commandBufferCount = 1;
    dfn.vkAllocateCommandBuffers(dev, &alloc, &cmd_);
  }

  if (fence_ == VK_NULL_HANDLE) {
    VkFenceCreateInfo fence_info{};
    fence_info.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
    fence_info.flags = VK_FENCE_CREATE_SIGNALED_BIT;
    dfn.vkCreateFence(dev, &fence_info, nullptr, &fence_);
  }

  dfn.vkWaitForFences(dev, 1, &fence_, VK_TRUE, UINT64_MAX);
  dfn.vkResetFences(dev, 1, &fence_);
  dfn.vkResetCommandBuffer(cmd_, 0);

  VkCommandBufferBeginInfo begin{};
  begin.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  dfn.vkBeginCommandBuffer(cmd_, &begin);
}

void NativeCommandBuffer::EndFrame() {
  if (!device_ || cmd_ == VK_NULL_HANDLE) return;
  device_->GetFunctions().vkEndCommandBuffer(cmd_);
}

void NativeCommandBuffer::Draw(uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex,
                              uint32_t first_instance) {
  if (!device_ || cmd_ == VK_NULL_HANDLE) return;
  device_->GetFunctions().vkCmdDraw(cmd_, vertex_count, instance_count, first_vertex, first_instance);
}

void NativeCommandBuffer::DrawIndexed(uint32_t index_count, uint32_t instance_count, uint32_t first_index,
                                     int32_t vertex_offset, uint32_t first_instance) {
  if (!device_ || cmd_ == VK_NULL_HANDLE) return;
  device_->GetFunctions().vkCmdDrawIndexed(cmd_, index_count, instance_count, first_index,
                                          vertex_offset, first_instance);
}

void NativeCommandBuffer::PipelineBarrier(VkPipelineStageFlags src_stage, VkPipelineStageFlags dst_stage) {
  if (!device_ || cmd_ == VK_NULL_HANDLE) return;
  VkMemoryBarrier mb{};
  mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
  mb.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
  mb.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
  device_->GetFunctions().vkCmdPipelineBarrier(cmd_, src_stage, dst_stage, 0, 1, &mb, 0, nullptr, 0,
                                              nullptr);
}

void NativeCommandBuffer::Submit() {
  if (!device_ || cmd_ == VK_NULL_HANDLE) return;
  const auto& dfn = device_->GetFunctions();
  auto queue_acq = device_->AcquireQueue(device_->GetQueueFamilyGraphicsCompute(), 0);
  VkSubmitInfo submit{};
  submit.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  submit.commandBufferCount = 1;
  submit.pCommandBuffers = &cmd_;
  dfn.vkQueueSubmit(queue_acq.GetQueue(), 1, &submit, fence_);
  dfn.vkWaitForFences(device_->GetDevice(), 1, &fence_, VK_TRUE, UINT64_MAX);
}

void NativeCommandBuffer::Present() {
  // Present requires swapchain integration; pending.
}

}  // namespace rex::gpu::vulkan
