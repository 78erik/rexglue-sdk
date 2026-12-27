#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "gpu/xenos/host/vulkan/api.h"

#include "gpu/xenos/host/vulkan/vulkan_device.h"
#include "gpu/xenos/native/native_renderer.h"
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu::vulkan {

/**
 * Cache of VkShaderModule objects built from translated Xenos shaders (SPIR-V).
 * Reuses the SDK's translated binaries; no new translator.
 */
class NativeShaderCache {
 public:
  explicit NativeShaderCache(const gpu::vulkan::VulkanDevice* device);
  ~NativeShaderCache();

  /** Returns a cached or newly created shader module for the given SPIR-V blob. */
  VkShaderModule GetOrCreate(const void* spirv_data, std::size_t spirv_size);

  void Clear();

 private:
  const gpu::vulkan::VulkanDevice* device_;
  std::unordered_map<std::size_t, VkShaderModule> modules_;
};

}  // namespace rex::gpu::vulkan
