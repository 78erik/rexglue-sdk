#include "gpu/xenos/native/shader_cache.h"

#include <functional>
#include <string_view>

namespace rex::gpu::vulkan {

NativeShaderCache::NativeShaderCache(const gpu::vulkan::VulkanDevice* device) : device_(device) {}

NativeShaderCache::~NativeShaderCache() { Clear(); }

VkShaderModule NativeShaderCache::GetOrCreate(const void* spirv_data, std::size_t spirv_size) {
  if (!spirv_data || spirv_size == 0 || !device_) {
    return VK_NULL_HANDLE;
  }
  std::string_view view(static_cast<const char*>(spirv_data), spirv_size);
  std::size_t key = std::hash<std::string_view>{}(view);
  auto it = modules_.find(key);
  if (it != modules_.end()) {
    return it->second;
  }
  VkShaderModuleCreateInfo create_info{};
  create_info.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  create_info.codeSize = spirv_size;
  create_info.pCode = reinterpret_cast<const std::uint32_t*>(spirv_data);
  VkShaderModule module = VK_NULL_HANDLE;
  if (device_->GetFunctions().vkCreateShaderModule(device_->GetDevice(), &create_info, nullptr,
                                                  &module) != VK_SUCCESS) {
    return VK_NULL_HANDLE;
  }
  modules_.emplace(key, module);
  return module;
}

void NativeShaderCache::Clear() {
  if (device_) {
    for (auto& entry : modules_) {
      if (entry.second != VK_NULL_HANDLE) {
        device_->GetFunctions().vkDestroyShaderModule(device_->GetDevice(), entry.second, nullptr);
      }
    }
  }
  modules_.clear();
}

}  // namespace rex::gpu::vulkan
