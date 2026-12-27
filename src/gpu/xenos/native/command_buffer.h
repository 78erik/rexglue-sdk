#pragma once

#include "gpu/xenos/host/vulkan/api.h"
#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/native/shader_cache.h"
#include "gpu/xenos/native/texture_cache.h"
#include "gpu/xenos/native/render_target.h"
#include "gpu/xenos/native/pipeline_cache.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Native command buffer: ties caches together and records native draws.
 */
class NativeCommandBuffer {
 public:
  NativeCommandBuffer(const gpu::vulkan::VulkanDevice* device);
  ~NativeCommandBuffer();

  void BeginFrame();
  void EndFrame();

  // Draw recording (translation from Xenos state is pending integration).
  void Draw(uint32_t vertex_count, uint32_t instance_count = 1, uint32_t first_vertex = 0,
            uint32_t first_instance = 0);
  void DrawIndexed(uint32_t index_count, uint32_t instance_count = 1, uint32_t first_index = 0,
                   int32_t vertex_offset = 0, uint32_t first_instance = 0);

  void PipelineBarrier(VkPipelineStageFlags src_stage, VkPipelineStageFlags dst_stage);

  void Submit();
  void Present();

  VkCommandBuffer GetCommandBuffer() const { return cmd_; }

  NativeShaderCache& Shaders() { return shaders_; }
  NativeTextureCache& Textures() { return textures_; }
  NativeRenderTargetManager& RenderTargets() { return render_targets_; }
  NativePipelineCache& Pipelines() { return pipelines_; }

 private:
  const gpu::vulkan::VulkanDevice* device_;
  VkCommandPool cmd_pool_ = VK_NULL_HANDLE;
  VkCommandBuffer cmd_ = VK_NULL_HANDLE;
  VkFence fence_ = VK_NULL_HANDLE;

  NativeShaderCache shaders_;
  NativeTextureCache textures_;
  NativeRenderTargetManager render_targets_;
  NativePipelineCache pipelines_;
};

}  // namespace rex::gpu::vulkan
