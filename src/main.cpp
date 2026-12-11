#include "ui/Browser.h"

#include <cstdlib>

#if defined(_WIN32)
#include <windows.h>
#include <objbase.h>
#endif

static void ConfigureEngineEnv() {
#if defined(_WIN32)
    _putenv_s("WEBKIT_ALLOW_UNIVERSAL_ACCESS_FROM_FILE_URLS", "1");
#else
    setenv("WEBKIT_ALLOW_UNIVERSAL_ACCESS_FROM_FILE_URLS", "1", 1);
#endif
}

#if defined(_WIN32)
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    // Enable Per-Monitor v2 DPI awareness for razor-sharp GPU rendering on HiDPI displays
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ConfigureEngineEnv();
    {
        ulb::Browser browser;
        browser.Run();
    }
    CoUninitialize();
    return 0;
}
#else
int main(int, char**) {
    ConfigureEngineEnv();
    ulb::Browser browser;
    browser.Run();
    return 0;
}
#endif
