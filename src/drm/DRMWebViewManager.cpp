#include "drm/DRMWebViewManager.h"
#include "core/Utils.h"

#include <sstream>

namespace ulb::drm {

DRMWebViewManager::DRMWebViewManager(DRMSettings* settings) : settings_(settings) {}

DRMWebViewManager::~DRMWebViewManager() {
    for (auto& [id, tab] : tabs_) {
        if (tab) tab->Close();
    }
    tabs_.clear();
}

DRMWebViewTab* DRMWebViewManager::CreateTab(uint64_t id, const DRMWebViewConfig& config, const DRMWebViewCallbacks& callbacks) {
    DestroyTab(id);
    auto tab = DRMWebViewTab::CreatePlatformTab(id, config, callbacks);
    auto* ptr = tab.get();
    tabs_[id] = std::move(tab);
    return ptr;
}

DRMWebViewTab* DRMWebViewManager::GetTab(uint64_t id) {
    auto it = tabs_.find(id);
    return it != tabs_.end() ? it->second.get() : nullptr;
}

bool DRMWebViewManager::HasTab(uint64_t id) const {
    return tabs_.find(id) != tabs_.end();
}

void DRMWebViewManager::DestroyTab(uint64_t id) {
    auto it = tabs_.find(id);
    if (it != tabs_.end()) {
        if (it->second) it->second->Close();
        tabs_.erase(it);
    }
}

void DRMWebViewManager::HideAll() {
    for (auto& [id, tab] : tabs_) {
        if (tab) tab->Hide();
    }
}

void DRMWebViewManager::SuspendInactive(uint64_t active_id) {
    for (auto& [id, tab] : tabs_) {
        if (id != active_id && tab && !tab->IsSuspended()) {
            tab->Suspend();
        }
    }
}

void DRMWebViewManager::ResizeAll(uint32_t width, uint32_t height, int32_t offset_x, int32_t offset_y) {
    for (auto& [id, tab] : tabs_) {
        if (tab) tab->Resize(width, height, offset_x, offset_y);
    }
}

std::string DRMWebViewManager::GetStatusJson() const {
    std::ostringstream o;
    o << "{"
      << "\"enabled\":" << (settings_ && settings_->IsEnabled() ? "true" : "false") << ","
      << "\"runtimeAvailable\":" << (DRMWebViewTab::IsRuntimeAvailable() ? "true" : "false") << ","
      << "\"backend\":\"" << util::EscapeJson(DRMWebViewTab::RuntimeBackendName()) << "\","
      << "\"activeDrmTabs\":" << tabs_.size()
      << "}";
    return o.str();
}

} // namespace ulb::drm
