#include "gpu/xenos/native/command_buffer.h"

namespace rex::gpu::vulkan {

NativeCommandBuffer::NativeCommandBuffer(const gpu::vulkan::VulkanDevice* device)
    : shaders_(device),
      textures_(device),
      render_targets_(device),
      pipelines_(device) {}

NativeCommandBuffer::~NativeCommandBuffer() {}

void NativeCommandBuffer::BeginFrame() {}
void NativeCommandBuffer::EndFrame() {}

}  // namespace rex::gpu::vulkan
