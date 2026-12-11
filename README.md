# Ultralight Browser v3.0.1

Next-generation native, zero-Chromium web browser powered by the **Ultralight GPU HTML Engine** (`https://ultralig.ht/`), written in modern **C++20** for extreme speed, near-zero overhead, and ultra-low RAM usage.

## Highlights
- **Pure-GPU Native Engine (No Chromium)**: Built on Ultralight SDK 1.4.0 (C++20 / Direct3D / Metal / OpenGL) with ultra-low memory footprint and instant cold startup.
- **Stabilized Zero-Overhead DRM Subsystem (`[DRM]` Badge)**: Lazy-initialized OS-native WebView delegation (WebView2 on Windows with dedicated child host HWND + atomic lifecycle guard, WebKit2GTK on Linux, WKWebView on macOS) for seamless YouTube, Netflix, Spotify, and Disney+ playback with idle hibernation.
- **Fluid Dribbble/Behance-Grade UI/UX**: Deep obsidian surfaces, customizable purple accent glow (`#8b5cf6`), spring-animated tab hover miniatures, hover color-fade + zoom-in micro-interactions on every clickable element, smooth tab close fade+scale-out, and startup transition into the custom **Ultralight Browser Homepage**.
- **Mobile & Portrait Adaptive Layout**: Responsive split-display (top/bottom on portrait, left/right on desktop), touch/swipe-to-open/close tabs & drawers, animated collapsible menus.
- **VS Code-Inspired Command Palette (`Ctrl+Shift+P` / `Ctrl+K`)**: Fuzzy command launcher, customizable shortcut presets (VS Code Hybrid, Chrome, Opera, Arc/Vim), and hidden **Build Window** (type `build` in Command Palette) for multiplatform builds & direct downloads.
- **Power-User Suite**: AI-Native Smart Tab Grouping & Workspaces, Real-Time Frecency Omnibox Engine (with calculator & bang shortcuts), Ad Blocker + Privacy Dashboard, Built-In VPN Tunnel Panel, Sandboxed Extension Marketplace with Automated Permission Prompts, Integrated Native Terminal (`Ctrl+~`), AI Copilot Code/Page Assistant, Offline-First Reading List, and Intelligent Session Memory.
- **Multiplatform Builds & CI/CD**: Automated GitHub Actions pipelines for **Windows (x64 & ARM64)**, **Linux (x64 & ARM64)**, **macOS (x64 & ARM64)**, and **Android (Universal ARM64 + x86_64 APK)**.

## Building Locally (Windows x64)
```powershell
cmake -B build -G "Visual Studio 17 2022" -A x64 -DWEBBROWSER_VERSION=3.0.1
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

## License
See [LICENSE](LICENSE).
