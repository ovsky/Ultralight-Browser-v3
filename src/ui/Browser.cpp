#include "ui/Browser.h"
#include "ui/UI.h"
#include "net/AdBlocker.h"
#include "core/Utils.h"
#include "core/Version.h"
#include "resource.h"

#include <Ultralight/platform/Config.h>
#include <Ultralight/platform/Platform.h>

#if defined(_WIN32)
#include <dwmapi.h>
#endif

namespace ulb {

Browser::Browser() {
    auto exe_dir = util::GetExecutableDir();
    auto assets_dir = exe_dir / "assets";
    std::string assets_path = assets_dir.string();

    ultralight::Settings app_settings;
    app_settings.developer_name = "Ultralight Browser Open Source";
    app_settings.app_name = "UltralightBrowserV3";
    app_settings.file_system_path = assets_path.c_str();
    app_settings.force_cpu_renderer = false;

    ultralight::Config config;
    config.resource_path_prefix = "resources/";
    config.font_hinting = ultralight::FontHinting::Normal;
    config.font_gamma = 1.8;
    config.scroll_timer_delay = 1.0 / 60.0;     // Stable 60Hz scroll pacing (eliminates wheel jitter)
    config.animation_timer_delay = 1.0 / 60.0;  // Stable 60Hz animation cadence
    config.max_update_time = 1.0 / 120.0;       // Fast responsive frame budget
    config.recycle_delay = 2.0;                 // Fast memory reclamation
    config.memory_cache_size = 24 * 1024 * 1024;
    config.page_cache_size = 0;                 // Zero hidden DOM page bloat
    config.override_ram_size = 256 * 1024 * 1024; // Keep JSC VM heaps compact and ultra-lean
    config.min_large_heap_size = 4 * 1024 * 1024;
    config.min_small_heap_size = 512 * 1024;
    config.user_stylesheet =
        "::-webkit-scrollbar{width:10px;height:10px;}"
        "::-webkit-scrollbar-track{background:transparent;}"
        "::-webkit-scrollbar-thumb{background:rgba(139,92,246,0.38);border-radius:999px;border:2px solid transparent;background-clip:content-box;}"
        "::-webkit-scrollbar-thumb:hover{background:rgba(139,92,246,0.68);background-clip:content-box;}";

    app_ = ultralight::App::Create(app_settings, config);

    window_ = ultralight::Window::Create(
        app_->main_monitor(),
        1320,
        840,
        false,
        ultralight::kWindowFlags_Resizable |
        ultralight::kWindowFlags_Borderless |
        ultralight::kWindowFlags_Maximizable);

    std::string title = std::string(kAppName) + " v" + kAppVersion;
    window_->SetTitle(title.c_str());

#if defined(_WIN32)
    HWND hwnd = static_cast<HWND>(window_->native_handle());
    if (hwnd) {
        bg_brush_ = CreateSolidBrush(RGB(11, 10, 18));
        SetClassLongPtrW(hwnd, GCLP_HBRBACKGROUND, reinterpret_cast<LONG_PTR>(bg_brush_));

        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE

        COLORREF obsidian = RGB(11, 10, 18);
        DwmSetWindowAttribute(hwnd, 35, &obsidian, sizeof(obsidian)); // DWMWA_CAPTION_COLOR

        DWORD corner_pref = 2; // DWMWCP_ROUND on Windows 11
        DwmSetWindowAttribute(hwnd, 33, &corner_pref, sizeof(corner_pref));

        HINSTANCE hInst = GetModuleHandleW(nullptr);
        HICON hBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_MYICON), IMAGE_ICON, 32, 32, LR_SHARED));
        HICON hSmall = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_MYICON), IMAGE_ICON, 16, 16, LR_SHARED));
        if (hBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
        if (hSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
    }
#endif

    adblocker_ = std::make_unique<AdBlocker>();
    adblocker_->LoadBlocklist((assets_dir / "data" / "blocklist.txt").string(), "ad");
    adblocker_->LoadDirectory((assets_dir / "filters").string());

    ui_ = std::make_unique<UI>(window_, adblocker_.get());
    window_->set_listener(ui_.get());
}

Browser::~Browser() {
    if (window_) window_->set_listener(nullptr);
    ui_.reset();
    window_ = nullptr;
    app_ = nullptr;
#if defined(_WIN32)
    if (bg_brush_) {
        DeleteObject(bg_brush_);
        bg_brush_ = nullptr;
    }
#endif
}

void Browser::Run() {
    if (app_) app_->Run();
}

} // namespace ulb
