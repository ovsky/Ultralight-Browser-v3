#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>

namespace ulb::drm {

struct DRMWebViewConfig {
    void* parent_window = nullptr;
    uint32_t width = 800;
    uint32_t height = 600;
    int32_t offset_x = 0;
    int32_t offset_y = 84;
    std::string initial_url;
};

struct DRMWebViewCallbacks {
    std::function<void(uint64_t, const std::string&)> on_title_changed;
    std::function<void(uint64_t, const std::string&)> on_url_changed;
    std::function<void(uint64_t, bool)> on_loading_changed;
    std::function<void(uint64_t, bool, bool)> on_nav_state_changed;
    std::function<void(uint64_t, const std::string&)> on_error;
};

class DRMWebViewTab {
public:
    DRMWebViewTab(uint64_t id, DRMWebViewConfig cfg, DRMWebViewCallbacks cb)
        : id_(id), config_(std::move(cfg)), callbacks_(std::move(cb)) {}
    virtual ~DRMWebViewTab() = default;

    uint64_t id() const { return id_; }

    virtual void LoadURL(const std::string& url) = 0;
    virtual void GoBack() = 0;
    virtual void GoForward() = 0;
    virtual void Reload() = 0;
    virtual void Stop() = 0;
    virtual void Resize(uint32_t width, uint32_t height, int32_t offset_x, int32_t offset_y) = 0;
    virtual void Show() = 0;
    virtual void Hide() = 0;
    virtual void Suspend() = 0;
    virtual void Resume() = 0;
    virtual void Close() = 0;

    virtual std::string GetTitle() const = 0;
    virtual std::string GetURL() const = 0;
    virtual bool CanGoBack() const = 0;
    virtual bool CanGoForward() const = 0;
    virtual bool IsSuspended() const = 0;

    static std::unique_ptr<DRMWebViewTab> CreatePlatformTab(
        uint64_t id, const DRMWebViewConfig& config, const DRMWebViewCallbacks& callbacks);

    static bool IsRuntimeAvailable();
    static std::string RuntimeBackendName();

protected:
    uint64_t id_;
    DRMWebViewConfig config_;
    DRMWebViewCallbacks callbacks_;
};

} // namespace ulb::drm
