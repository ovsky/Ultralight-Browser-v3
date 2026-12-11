#pragma once

#include "drm/DRMSettings.h"
#include "drm/DRMWebViewTab.h"

#include <memory>
#include <unordered_map>

namespace ulb::drm {

class DRMWebViewManager {
public:
    explicit DRMWebViewManager(DRMSettings* settings);
    ~DRMWebViewManager();

    DRMWebViewTab* CreateTab(uint64_t id, const DRMWebViewConfig& config, const DRMWebViewCallbacks& callbacks);
    DRMWebViewTab* GetTab(uint64_t id);
    bool HasTab(uint64_t id) const;
    void DestroyTab(uint64_t id);
    void HideAll();
    void SuspendInactive(uint64_t active_id);
    void ResizeAll(uint32_t width, uint32_t height, int32_t offset_x, int32_t offset_y);

    std::string GetStatusJson() const;

private:
    DRMSettings* settings_ = nullptr;
    std::unordered_map<uint64_t, std::unique_ptr<DRMWebViewTab>> tabs_;
};

} // namespace ulb::drm
