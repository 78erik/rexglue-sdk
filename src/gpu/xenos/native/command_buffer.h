#pragma once

#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/native/shader_cache.h"
#include "gpu/xenos/native/texture_cache.h"
#include "gpu/xenos/native/render_target.h"
#include "gpu/xenos/native/pipeline_cache.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Native command buffer: ties shader/texture/RT/pipeline caches into a frame.
 * Actual draw translation is pending (Módulo 6 integration).
 */
class NativeCommandBuffer {
 public:
  NativeCommandBuffer(const gpu::vulkan::VulkanDevice* device);
  ~NativeCommandBuffer();

  void BeginFrame();
  void EndFrame();

  NativeShaderCache& Shaders() { return shaders_; }
  NativeTextureCache& Textures() { return textures_; }
  NativeRenderTargetManager& RenderTargets() { return render_targets_; }
  NativePipelineCache& Pipelines() { return pipelines_; }

 private:
  NativeShaderCache shaders_;
  NativeTextureCache textures_;
  NativeRenderTargetManager render_targets_;
  NativePipelineCache pipelines_;
};

}  // namespace rex::gpu::vulkan
