/**
 * @file        rex/main_android.h
 * @brief       Android platform entry/helpers used by the ReX runtime.
 *
 * @copyright   Copyright (c) 2026 Tom Clay <tomc@tctechstuff.com>
 *              All rights reserved.
 *
 * @license     BSD 3-Clause License
 *              See LICENSE file in the project root for full license text.
 */

#pragma once

#include <rex/platform.h>

#if REX_PLATFORM_ANDROID

#include <cstdint>

#if __has_include(<android/api-level.h>)
#include <android/api-level.h>
#endif

namespace rex {

inline int GetAndroidAPILevel() {
#if defined(__ANDROID_API__)
  // android_get_device_api_level() is available on API 29+ headers, but the
  // NDK also exposes __ANDROID_API__ at compile time; prefer the runtime value
  // when available.
#endif
#if __has_include(<android/api-level.h>)
  return android_get_device_api_level();
#else
  return __ANDROID_API__;
#endif
}

}  // namespace rex

#endif  // REX_PLATFORM_ANDROID
