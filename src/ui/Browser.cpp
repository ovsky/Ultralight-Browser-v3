#include "ui/Browser.h"
#include "ui/UI.h"
#include "net/AdBlocker.h"
#include "core/Version.h"
#include "resource.h"

#include <Ultralight/platform/Config.h>
#include <Ultralight/platform/Platform.h>

#if defined(_WIN32)
#include <dwmapi.h>
#endif

namespace ulb {

Browser::Browser() {
    ultralight::Settings app_settings;
    app_settings.developer_name = "Ultralight Browser Open Source";
    app_settings.app_name = "UltralightBrowserV3";
    app_settings.file_system_path = "./assets";
    app_settings.force_cpu_renderer = false;

    ultralight::Config config;
    config.resource_path_prefix = "resources/";
    config.scroll_timer_delay = 1.0 / 120.0; // Silky 120Hz scroll cadence
    config.animation_timer_delay = 1.0 / 120.0;
    config.recycle_delay = 1.0;              // Aggressive memory reclamation
    config.memory_cache_size = 16 * 1024 * 1024; // Ultra-lean 16MB cache cap
    config.page_cache_size = 0;              // Zero hidden DOM page bloat

    app_ = ultralight::App::Create(app_settings, config);

    window_ = ultralight::Window::Create(
        app_->main_monitor(),
        1280,
        820,
        false,
        ultralight::kWindowFlags_Resizable |
        ultralight::kWindowFlags_Borderless |
        ultralight::kWindowFlags_Maximizable);

    std::string title = std::string(kAppName) + " v" + kAppVersion;
    window_->SetTitle(title.c_str());

#if defined(_WIN32)
    HWND hwnd = static_cast<HWND>(window_->native_handle());
    if (hwnd) {
        // Deep obsidian native background brush (zero white flash on startup!)
        bg_brush_ = CreateSolidBrush(RGB(11, 10, 18));
        SetClassLongPtrW(hwnd, GCLP_HBRBACKGROUND, reinterpret_cast<LONG_PTR>(bg_brush_));

        BOOL dark = TRUE;
        DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark)); // DWMWA_USE_IMMERSIVE_DARK_MODE

        COLORREF obsidian = RGB(11, 10, 18);
        DwmSetWindowAttribute(hwnd, 35, &obsidian, sizeof(obsidian)); // DWMWA_CAPTION_COLOR

        // Windows 11 rounded corners
        DWORD corner_pref = 2; // DWMWCP_ROUND
        DwmSetWindowAttribute(hwnd, 33, &corner_pref, sizeof(corner_pref));

        HINSTANCE hInst = GetModuleHandleW(nullptr);
        HICON hBig = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_MYICON), IMAGE_ICON, 32, 32, LR_SHARED));
        HICON hSmall = static_cast<HICON>(LoadImageW(hInst, MAKEINTRESOURCEW(IDI_MYICON), IMAGE_ICON, 16, 16, LR_SHARED));
        if (hBig) SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hBig));
        if (hSmall) SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hSmall));
    }
#endif

    adblocker_ = std::make_unique<AdBlocker>();
    adblocker_->LoadBlocklist("assets/data/blocklist.txt", "ad");
    adblocker_->LoadDirectory("assets/filters");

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
