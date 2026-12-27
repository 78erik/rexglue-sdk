#pragma once

#include "gpu/xenos/native/native_renderer.h"

namespace rex::gpu::vulkan {

class NativeRendererVulkan : public NativeRenderer {
 public:
  bool Initialize() override { return false; }  // not implemented yet -> fallback
  void Shutdown() override {}
  void BeginFrame() override {}
  void EndFrame() override {}
  bool IsActive() const override { return false; }
};

}  // namespace rex::gpu::vulkan
PY