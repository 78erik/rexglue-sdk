#include "gpu/xenos/native/pipeline_cache.h"

namespace rex::gpu::vulkan {

NativePipelineCache::NativePipelineCache(const gpu::vulkan::VulkanDevice* device) : device_(device) {}

NativePipelineCache::~NativePipelineCache() { Clear(); }

VkRenderPass NativePipelineCache::GetOrCreateRenderPass(VkFormat color_format, VkFormat depth_format,
                                                       VkSampleCountFlagBits samples) {
  uint64_t key = (static_cast<uint64_t>(color_format) << 32) |
                 (static_cast<uint64_t>(depth_format) << 8) | samples;
  auto it = render_passes_.find(key);
  if (it != render_passes_.end()) return it->second;

  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  VkAttachmentDescription attachments[2]{};
  // Color
  attachments[0].format = color_format;
  attachments[0].samples = samples;
  attachments[0].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
  attachments[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  attachments[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
  attachments[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
  attachments[0].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  attachments[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  // Depth
  attachments[1].format = depth_format;
  attachments[1].samples = samples;
  attachments[1].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
  attachments[1].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  attachments[1].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
  attachments[1].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
  attachments[1].initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
  attachments[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

  VkAttachmentReference color_ref{};
  color_ref.attachment = 0;
  color_ref.layout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
  VkAttachmentReference depth_ref{};
  depth_ref.attachment = 1;
  depth_ref.layout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;

  VkSubpassDescription subpass{};
  subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
  subpass.colorAttachmentCount = 1;
  subpass.pColorAttachments = &color_ref;
  subpass.pDepthStencilAttachment = &depth_ref;

  VkRenderPassCreateInfo rp_info{};
  rp_info.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
  rp_info.attachmentCount = 2;
  rp_info.pAttachments = attachments;
  rp_info.subpassCount = 1;
  rp_info.pSubpasses = &subpass;

  VkRenderPass rp = VK_NULL_HANDLE;
  if (dfn.vkCreateRenderPass(dev, &rp_info, nullptr, &rp) != VK_SUCCESS) {
    return VK_NULL_HANDLE;
  }
  render_passes_[key] = rp;
  return rp;
}

VkPipelineLayout NativePipelineCache::GetOrCreateLayout() {
  if (layout_ != VK_NULL_HANDLE) return layout_;
  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  VkPipelineLayoutCreateInfo layout_info{};
  layout_info.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  layout_info.setLayoutCount = 0;
  layout_info.pSetLayouts = nullptr;
  layout_info.pushConstantRangeCount = 0;
  layout_info.pPushConstantRanges = nullptr;

  if (dfn.vkCreatePipelineLayout(dev, &layout_info, nullptr, &layout_) != VK_SUCCESS) {
    return VK_NULL_HANDLE;
  }
  return layout_;
}

VkPipeline NativePipelineCache::GetOrCreate(const NativePipelineState& state) {
  auto it = pipelines_.find(state);
  if (it != pipelines_.end()) return it->second;

  if (!device_ || state.vertex_shader == VK_NULL_HANDLE) return VK_NULL_HANDLE;

  const auto& dfn = device_->GetFunctions();
  const VkDevice dev = device_->GetDevice();

  VkRenderPass rp = GetOrCreateRenderPass(state.color_format, state.depth_format, state.samples);
  VkPipelineLayout layout = GetOrCreateLayout();
  if (rp == VK_NULL_HANDLE || layout == VK_NULL_HANDLE) return VK_NULL_HANDLE;

  VkPipelineShaderStageCreateInfo stages[2]{};
  stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
  stages[0].module = state.vertex_shader;
  stages[0].pName = "main";
  stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
  stages[1].module = state.pixel_shader != VK_NULL_HANDLE ? state.pixel_shader : state.vertex_shader;
  stages[1].pName = "main";

  VkPipelineVertexInputStateCreateInfo vertex_input{};
  vertex_input.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

  VkPipelineInputAssemblyStateCreateInfo input_assembly{};
  input_assembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  input_assembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

  VkPipelineViewportStateCreateInfo viewport_state{};
  viewport_state.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
  viewport_state.viewportCount = 1;
  viewport_state.pViewports = &state.viewport;
  viewport_state.scissorCount = 1;
  viewport_state.pScissors = &state.scissor;

  VkPipelineRasterizationStateCreateInfo rasterizer = state.rasterizer;
  if (rasterizer.sType == 0) {
    rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    rasterizer.cullMode = VK_CULL_MODE_NONE;
    rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rasterizer.lineWidth = 1.0f;
  }

  VkPipelineMultisampleStateCreateInfo multisample = state.multisample;
  if (multisample.sType == 0) {
    multisample.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    multisample.rasterizationSamples = state.samples;
  }

  VkPipelineDepthStencilStateCreateInfo depth_stencil = state.depth_stencil;
  if (depth_stencil.sType == 0) {
    depth_stencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    depth_stencil.depthTestEnable = VK_TRUE;
    depth_stencil.depthWriteEnable = VK_TRUE;
    depth_stencil.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
  }

  VkPipelineColorBlendStateCreateInfo color_blend = state.color_blend;
  std::vector<VkPipelineColorBlendAttachmentState> attachments = state.blend_attachments;
  if (color_blend.sType == 0) {
    color_blend.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    color_blend.attachmentCount = 1;
    VkPipelineColorBlendAttachmentState att{};
    att.colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                        VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT;
    att.blendEnable = VK_FALSE;
    if (attachments.empty()) attachments.push_back(att);
    color_blend.pAttachments = attachments.data();
  }
  if (color_blend.pAttachments == nullptr && !attachments.empty()) {
    color_blend.pAttachments = attachments.data();
    color_blend.attachmentCount = static_cast<uint32_t>(attachments.size());
  }

  static const VkDynamicState kDynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT,
                                                 VK_DYNAMIC_STATE_SCISSOR};
  VkPipelineDynamicStateCreateInfo dynamic_state{};
  dynamic_state.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  dynamic_state.dynamicStateCount = 2;
  dynamic_state.pDynamicStates = kDynamicStates;

  VkGraphicsPipelineCreateInfo pipeline_info{};
  pipeline_info.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
  pipeline_info.stageCount = state.pixel_shader != VK_NULL_HANDLE ? 2 : 1;
  pipeline_info.pStages = stages;
  pipeline_info.pVertexInputState = &vertex_input;
  pipeline_info.pInputAssemblyState = &input_assembly;
  pipeline_info.pViewportState = &viewport_state;
  pipeline_info.pRasterizationState = &rasterizer;
  pipeline_info.pMultisampleState = &multisample;
  pipeline_info.pDepthStencilState = &depth_stencil;
  pipeline_info.pColorBlendState = &color_blend;
  pipeline_info.pDynamicState = &dynamic_state;
  pipeline_info.layout = layout;
  pipeline_info.renderPass = rp;
  pipeline_info.subpass = 0;

  VkPipeline pipeline = VK_NULL_HANDLE;
  if (dfn.vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &pipeline_info, nullptr, &pipeline) !=
      VK_SUCCESS) {
    return VK_NULL_HANDLE;
  }
  pipelines_[state] = pipeline;
  return pipeline;
}

void NativePipelineCache::Clear() {
  if (device_) {
    const auto& dfn = device_->GetFunctions();
    const VkDevice dev = device_->GetDevice();
    for (auto& kv : pipelines_) {
      if (kv.second != VK_NULL_HANDLE) {
        dfn.vkDestroyPipeline(dev, kv.second, nullptr);
      }
    }
    for (auto& kv : render_passes_) {
      if (kv.second != VK_NULL_HANDLE) {
        dfn.vkDestroyRenderPass(dev, kv.second, nullptr);
      }
    }
    if (layout_ != VK_NULL_HANDLE) {
      dfn.vkDestroyPipelineLayout(dev, layout_, nullptr);
      layout_ = VK_NULL_HANDLE;
    }
  }
  pipelines_.clear();
  render_passes_.clear();
}

}  // namespace rex::gpu::vulkan
