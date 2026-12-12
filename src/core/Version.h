#pragma once

namespace ulb {

#ifndef ULB_VERSION_STRING
#define ULB_VERSION_STRING "3.0.3"
#endif

inline constexpr const char* kAppName = "Ultralight Browser";
inline constexpr const char* kAppVersion = ULB_VERSION_STRING;
inline constexpr const char* kEngineName = "Ultralight GPU HTML Engine (Pure-GPU, Zero-Chromium)";
inline constexpr const char* kRepoSlug = "ovsky/Ultralight-Browser-v3";

#if defined(_WIN32)
  #if defined(_M_ARM64) || defined(__aarch64__)
    inline constexpr const char* kPlatformId = "windows-arm64";
    inline constexpr const char* kPlatformLabel = "Windows ARM64";
  #else
    inline constexpr const char* kPlatformId = "windows-x64";
    inline constexpr const char* kPlatformLabel = "Windows x64";
  #endif
#elif defined(__APPLE__)
  #if defined(__aarch64__) || defined(__arm64__)
    inline constexpr const char* kPlatformId = "macos-arm64";
    inline constexpr const char* kPlatformLabel = "macOS ARM64";
  #else
    inline constexpr const char* kPlatformId = "macos-x64";
    inline constexpr const char* kPlatformLabel = "macOS x64";
  #endif
#else
  #if defined(__aarch64__) || defined(__arm64__)
    inline constexpr const char* kPlatformId = "linux-arm64";
    inline constexpr const char* kPlatformLabel = "Linux ARM64";
  #else
    inline constexpr const char* kPlatformId = "linux-x64";
    inline constexpr const char* kPlatformLabel = "Linux x64";
  #endif
#endif

} // namespace ulb
