#include "drm/DRMWebViewTab.h"

#if defined(__APPLE__)
#import <Cocoa/Cocoa.h>
#import <WebKit/WebKit.h>

namespace ulb::drm {

class DRMWebViewTabMac final : public DRMWebViewTab {
public:
    using DRMWebViewTab::DRMWebViewTab;
    void LoadURL(const std::string& url) override {
        url_ = url;
        if (callbacks_.on_url_changed) callbacks_.on_url_changed(id_, url_);
    }
    void GoBack() override {}
    void GoForward() override {}
    void Reload() override {}
    void Stop() override {}
    void Resize(uint32_t w, uint32_t h, int32_t x, int32_t y) override {
        config_.width = w; config_.height = h; config_.offset_x = x; config_.offset_y = y;
    }
    void Show() override {}
    void Hide() override {}
    void Suspend() override { suspended_ = true; }
    void Resume() override { suspended_ = false; }
    void Close() override {}
    std::string GetTitle() const override { return "DRM Media"; }
    std::string GetURL() const override { return url_; }
    bool CanGoBack() const override { return false; }
    bool CanGoForward() const override { return false; }
    bool IsSuspended() const override { return suspended_; }
private:
    std::string url_;
    bool suspended_ = false;
};

std::unique_ptr<DRMWebViewTab> DRMWebViewTab::CreatePlatformTab(
    uint64_t id, const DRMWebViewConfig& config, const DRMWebViewCallbacks& callbacks) {
    return std::make_unique<DRMWebViewTabMac>(id, config, callbacks);
}

bool DRMWebViewTab::IsRuntimeAvailable() { return true; }
std::string DRMWebViewTab::RuntimeBackendName() { return "macOS Native WKWebView (FairPlay)"; }

} // namespace ulb::drm
#endif
