/**
 * @file        gpu/xenos/native/native_renderer.h
 *
 * @brief       Interface for the experimental native renderer (MGS5).
 *
 * The native renderer bypasses Xenos emulation and renders directly via Vulkan/D3D12.
 * It is opt-in (gpu.xenos.native_renderer) and falls back to Xenos on failure.
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 */

#pragma once

#include <cstdint>

#include <rex/types.h>
#include "gpu/xenos/xenos_export.h"

namespace rex::gpu {

class REX_GPU_XENOS_API NativeRenderer {
 public:
  virtual ~NativeRenderer() = default;

  /** Initialize the native backend. Returns false on failure (caller falls back to Xenos). */
  virtual bool Initialize() = 0;
  virtual void Shutdown() = 0;

  virtual void BeginFrame() = 0;
  virtual void EndFrame() = 0;

  /** Returns true if the native path is active for this frame. */
  virtual bool IsActive() const = 0;
};

}  // namespace rex::gpu
PY