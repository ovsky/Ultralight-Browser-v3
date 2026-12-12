#pragma once

#include <AppCore/AppCore.h>
#include <AppCore/JSHelpers.h>

#include "core/BookmarkStore.h"
#include "core/BuildManager.h"
#include "core/DownloadManager.h"
#include "core/ExtensionManager.h"
#include "core/OmniboxEngine.h"
#include "core/Settings.h"
#include "core/TerminalRunner.h"
#include "core/WorkspaceManager.h"
#include "drm/DRMSettings.h"
#include "drm/DRMWebViewManager.h"
#include "net/VpnTunnelManager.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace ulb {

class AdBlocker;
class Tab;

struct TabEntry {
    uint64_t id = 0;
    std::unique_ptr<Tab> ul_tab;
    bool is_drm = false;
    std::string title = "Ultralight Browser";
    std::string url = "file:///pages/homepage.html";
    std::string workspace_id = "ws-focus";
    bool is_loading = false;
    bool can_go_back = false;
    bool can_go_forward = false;
};

class UI : public ultralight::WindowListener,
           public ultralight::LoadListener,
           public ultralight::ViewListener {
public:
    UI(ultralight::RefPtr<ultralight::Window> window, AdBlocker* adblocker);
    ~UI() override;

    ultralight::RefPtr<ultralight::Window> window() { return window_; }
    DownloadManager* download_manager() { return download_manager_.get(); }
    AdBlocker* adblocker() { return adblocker_; }
    ExtensionManager* extension_manager() { return extension_manager_.get(); }

    uint64_t CreateTab(const std::string& url = "file:///pages/homepage.html", bool activate = true);
    void CloseTab(uint64_t id);
    void ActivateTab(uint64_t id);
    void NavigateTab(uint64_t id, const std::string& raw_input);
    void ToggleSplitView(uint64_t secondary_tab_id = 0);

    void NotifyTabChanged(uint64_t id);
    void OnTabUrlUpdated(uint64_t id, const std::string& url, const std::string& title);
    void BindHomepageBridge(ultralight::View* view);

    // WindowListener
    void OnClose(ultralight::Window* window) override;
    void OnResize(ultralight::Window* window, uint32_t width_px, uint32_t height_px) override;
    bool OnKeyEvent(const ultralight::KeyEvent& evt) override;
    bool OnScrollEvent(const ultralight::ScrollEvent& evt) override;

    // LoadListener
    void OnDOMReady(ultralight::View* caller, uint64_t frame_id, bool is_main_frame, const ultralight::String& url) override;

    // ViewListener
    void OnChangeCursor(ultralight::View* caller, ultralight::Cursor cursor) override;

private:
    void BindChromeBridge(ultralight::View* view);
    void LayoutViews();
    void SetChromeExpanded(bool expanded);
    void PushStateToChrome();
    std::string BuildTabsStateJson() const;
    std::string BuildTelemetryJson() const;
    void ConvertTabToDrm(TabEntry& entry, const std::string& url);
    void ConvertTabToUltralight(TabEntry& entry, const std::string& url);
    void ApplyWindowTheme();
    uint32_t ChromeHeightPx() const;

    // JS Callbacks
    void JS_WindowMinimize(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_WindowMaximize(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_WindowClose(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_WindowDrag(const ultralight::JSObject&, const ultralight::JSArgs&);

    void JS_NewTab(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_CloseTab(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_ActivateTab(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_Navigate(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_Back(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_Forward(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_Reload(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_Stop(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_ToggleSplitView(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_SetChromeExpanded(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_HibernateInactive(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_HibernateTab(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_OpenChromePanel(const ultralight::JSObject&, const ultralight::JSArgs& args);

    ultralight::JSValue JS_GetFullState(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_GetSuggestions(const ultralight::JSObject&, const ultralight::JSArgs& args);
    ultralight::JSValue JS_GetTelemetry(const ultralight::JSObject&, const ultralight::JSArgs&);

    // Workspaces & AI auto-group
    void JS_SetWorkspace(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_CreateWorkspace(const ultralight::JSObject&, const ultralight::JSArgs& args);
    void JS_AiAutoGroupTabs(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_ExportSyncBundle(const ultralight::JSObject&, const ultralight::JSArgs&);

    // Settings, Bookmarks, Downloads
    ultralight::JSValue JS_GetSettings(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_UpdateSetting(const ultralight::JSObject&, const ultralight::JSArgs& args);
    ultralight::JSValue JS_ToggleBookmark(const ultralight::JSObject&, const ultralight::JSArgs& args);
    ultralight::JSValue JS_GetBookmarks(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_GetDownloads(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_DownloadAction(const ultralight::JSObject&, const ultralight::JSArgs& args);

    // Privacy, AdBlock, VPN, DRM
    ultralight::JSValue JS_GetPrivacyStats(const ultralight::JSObject&, const ultralight::JSArgs&);
    void JS_ToggleAdblock(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_GetVpnStatus(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_VpnAction(const ultralight::JSObject&, const ultralight::JSArgs& args);
    ultralight::JSValue JS_GetDrmStatus(const ultralight::JSObject&, const ultralight::JSArgs&);

    // Extensions & Marketplace
    ultralight::JSValue JS_GetExtensions(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_ExtensionAction(const ultralight::JSObject&, const ultralight::JSArgs& args);

    // Integrated Terminal & Chromium Importer
    ultralight::JSValue JS_RunTerminal(const ultralight::JSObject&, const ultralight::JSArgs& args);
    ultralight::JSValue JS_DetectChromiumBrowsers(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_ImportChromiumData(const ultralight::JSObject&, const ultralight::JSArgs& args);

    // Command Palette "build" -> Build Window
    ultralight::JSValue JS_GetBuildMatrix(const ultralight::JSObject&, const ultralight::JSArgs&);
    ultralight::JSValue JS_BuildAction(const ultralight::JSObject&, const ultralight::JSArgs& args);

    ultralight::RefPtr<ultralight::Window> window_;
    ultralight::RefPtr<ultralight::Overlay> chrome_overlay_;
    AdBlocker* adblocker_ = nullptr;

    std::unique_ptr<SettingsStore> settings_store_;
    std::unique_ptr<OmniboxEngine> omnibox_;
    std::unique_ptr<WorkspaceManager> workspaces_;
    std::unique_ptr<BookmarkStore> bookmarks_;
    std::unique_ptr<DownloadManager> download_manager_;
    std::unique_ptr<ExtensionManager> extension_manager_;
    std::unique_ptr<VpnTunnelManager> vpn_;
    std::unique_ptr<TerminalRunner> terminal_;
    std::unique_ptr<BuildManager> build_manager_;
    std::unique_ptr<drm::DRMSettings> drm_settings_;
    std::unique_ptr<drm::DRMWebViewManager> drm_manager_;

    std::vector<std::unique_ptr<TabEntry>> tabs_;
    uint64_t next_tab_id_ = 1;
    uint64_t active_tab_id_ = 0;
    uint64_t split_tab_id_ = 0;
    bool split_view_active_ = false;
    bool chrome_expanded_ = false;
    bool chrome_ready_ = false;
};

} // namespace ulb
