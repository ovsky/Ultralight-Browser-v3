#pragma once

#include <AppCore/AppCore.h>
#include <memory>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace ulb {

class AdBlocker;
class UI;

class Browser {
public:
    Browser();
    ~Browser();

    void Run();

private:
    ultralight::RefPtr<ultralight::App> app_;
    ultralight::RefPtr<ultralight::Window> window_;
    std::unique_ptr<AdBlocker> adblocker_;
    std::unique_ptr<UI> ui_;

#if defined(_WIN32)
    HBRUSH bg_brush_ = nullptr;
#endif
};

} // namespace ulb
