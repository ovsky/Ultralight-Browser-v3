#include "ui/UI.h"
#include "ui/Tab.h"
#include "core/ChromiumImporter.h"
#include "core/Utils.h"
#include "core/Version.h"
#include "net/AdBlocker.h"

#include <algorithm>
#include <cmath>
#include <sstream>

#if defined(_WIN32)
#include <windows.h>
#endif

namespace ulb {
using namespace ultralight;

namespace {
std::string ArgToStdString(const ultralight::JSArgs& args, size_t idx) {
    if (idx >= args.size()) return {};
    ultralight::String s = args[idx].ToString();
    return s.utf8().data();
}

uint64_t ArgToUint64(const ultralight::JSArgs& args, size_t idx) {
    if (idx >= args.size()) return 0;
    return static_cast<uint64_t>(args[idx].ToNumber());
}
} // namespace

UI::UI(ultralight::RefPtr<ultralight::Window> window, AdBlocker* adblocker)
    : window_(window), adblocker_(adblocker) {
    settings_store_ = std::make_unique<SettingsStore>();
    settings_store_->Load();

    omnibox_ = std::make_unique<OmniboxEngine>();
    workspaces_ = std::make_unique<WorkspaceManager>();
    bookmarks_ = std::make_unique<BookmarkStore>();
    bookmarks_->Load();

    download_manager_ = std::make_unique<DownloadManager>();
    download_manager_->SetOnChange([this]() { PushStateToChrome(); });

    extension_manager_ = std::make_unique<ExtensionManager>();
    extension_manager_->LoadInstalledFromDisk();

    vpn_ = std::make_unique<VpnTunnelManager>();
    terminal_ = std::make_unique<TerminalRunner>();
    build_manager_ = std::make_unique<BuildManager>();

    drm_settings_ = std::make_unique<drm::DRMSettings>(util::GetExecutableDir() / "assets" / "data" / "drm_sites.json");
    drm_settings_->Load();
    drm_settings_->SetEnabled(settings_store_->settings().enable_drm_webview);
    drm_manager_ = std::make_unique<drm::DRMWebViewManager>(drm_settings_.get());

    if (adblocker_) {
        adblocker_->SetEnabled(settings_store_->settings().enable_adblock);
    }

    // Create GPU-accelerated transparent chrome overlay
    ultralight::ViewConfig chrome_cfg;
    chrome_cfg.initial_device_scale = window_->scale();
    chrome_cfg.is_transparent = true;
    chrome_cfg.is_accelerated = true;
    chrome_cfg.enable_javascript = true;

    auto renderer = ultralight::App::instance()->renderer();
    auto chrome_view = renderer->CreateView(window_->width(), ChromeHeightPx(), chrome_cfg, nullptr);
    chrome_overlay_ = ultralight::Overlay::Create(window_, chrome_view, 0, 0);
    chrome_view->set_load_listener(this);
    chrome_view->set_view_listener(this);
    chrome_view->LoadURL("file:///pages/ui.html");

    // Open initial animated Ultralight Browser Homepage tab!
    CreateTab("file:///pages/homepage.html", true);
    LayoutViews();
}

UI::~UI() {
    if (drm_manager_) drm_manager_->HideAll();
    tabs_.clear();
    if (chrome_overlay_ && chrome_overlay_->view()) {
        chrome_overlay_->view()->set_load_listener(nullptr);
        chrome_overlay_->view()->set_view_listener(nullptr);
    }
    chrome_overlay_ = nullptr;
}

uint32_t UI::ChromeHeightPx() const {
    uint32_t logical_w = static_cast<uint32_t>(window_->width() / std::max(1.0, window_->scale()));
    bool mobile = settings_store_->settings().mobile_layout_forced || logical_w <= 760;
    uint32_t logical_h = mobile ? 112 : (settings_store_->settings().compact_tabs ? 100 : 108);
    return static_cast<uint32_t>(std::round(logical_h * window_->scale()));
}

uint64_t UI::CreateTab(const std::string& raw_url, bool activate) {
    uint64_t id = next_tab_id_++;
    std::string url = util::NormalizeUrl(raw_url, settings_store_->settings().default_search_engine);

    auto entry = std::make_unique<TabEntry>();
    entry->id = id;
    entry->url = url;
    entry->title = (url.find("homepage.html") != std::string::npos) ? "Ultralight Browser" : util::ExtractHost(url);
    entry->workspace_id = settings_store_->settings().ai_auto_group_tabs
                              ? WorkspaceManager::ClassifyUrlWorkspace(url, entry->title)
                              : workspaces_->active_workspace_id();

    workspaces_->AssignTabToWorkspace(id, entry->workspace_id);

    uint32_t top_y = ChromeHeightPx();
    uint32_t content_h = window_->height() > top_y ? (window_->height() - top_y) : 400;

    if (drm_settings_->IsDRMRequired(url)) {
        ConvertTabToDrm(*entry, url);
    } else {
        const auto& s = settings_store_->settings();
        entry->ul_tab = std::make_unique<Tab>(
            this, id, window_->width(), content_h, 0, static_cast<int>(top_y),
            s.use_custom_user_agent ? s.custom_user_agent : "",
            s.enable_javascript, s.hardware_acceleration);
        entry->ul_tab->LoadURL(url);
    }

    tabs_.push_back(std::move(entry));
    if (activate || active_tab_id_ == 0) {
        ActivateTab(id);
    } else {
        LayoutViews();
        PushStateToChrome();
    }
    return id;
}

void UI::CloseTab(uint64_t id) {
    auto it = std::find_if(tabs_.begin(), tabs_.end(), [id](const auto& t) { return t->id == id; });
    if (it == tabs_.end()) return;

    if ((*it)->is_drm) {
        drm_manager_->DestroyTab(id);
    }
    workspaces_->RemoveTab(id);
    size_t idx = static_cast<size_t>(std::distance(tabs_.begin(), it));
    tabs_.erase(it);

    if (split_tab_id_ == id) {
        split_tab_id_ = 0;
        split_view_active_ = false;
    }

    if (tabs_.empty()) {
        active_tab_id_ = 0;
        CreateTab("file:///pages/homepage.html", true);
        return;
    }

    if (active_tab_id_ == id) {
        size_t next_idx = idx > 0 ? idx - 1 : 0;
        active_tab_id_ = tabs_[next_idx]->id;
    }
    LayoutViews();
    PushStateToChrome();
}

void UI::ActivateTab(uint64_t id) {
    active_tab_id_ = id;
    if (settings_store_->settings().tab_hibernation_enabled) {
        drm_manager_->SuspendInactive(active_tab_id_);
    }
    LayoutViews();
    PushStateToChrome();
}

void UI::ConvertTabToDrm(TabEntry& entry, const std::string& url) {
    entry.ul_tab.reset();
    entry.is_drm = true;
    entry.url = url;
    entry.title = util::ExtractHost(url);

    uint32_t top_y = ChromeHeightPx();
    uint32_t content_h = window_->height() > top_y ? (window_->height() - top_y) : 400;

    drm::DRMWebViewConfig cfg;
    cfg.parent_window = window_->native_handle();
    cfg.width = window_->width();
    cfg.height = content_h;
    cfg.offset_x = 0;
    cfg.offset_y = static_cast<int32_t>(top_y);
    cfg.initial_url = url;

    drm::DRMWebViewCallbacks cb;
    cb.on_title_changed = [this](uint64_t tid, const std::string& title) {
        for (auto& t : tabs_) {
            if (t->id == tid) { t->title = title; break; }
        }
        PushStateToChrome();
    };
    cb.on_url_changed = [this](uint64_t tid, const std::string& new_url) {
        for (auto& t : tabs_) {
            if (t->id == tid) {
                t->url = new_url;
                omnibox_->RecordVisit(new_url, t->title);
                break;
            }
        }
        PushStateToChrome();
    };
    cb.on_loading_changed = [this](uint64_t tid, bool loading) {
        for (auto& t : tabs_) {
            if (t->id == tid) { t->is_loading = loading; break; }
        }
        PushStateToChrome();
    };
    cb.on_nav_state_changed = [this](uint64_t tid, bool back, bool fwd) {
        for (auto& t : tabs_) {
            if (t->id == tid) {
                t->can_go_back = back;
                t->can_go_forward = fwd;
                break;
            }
        }
        PushStateToChrome();
    };

    drm_manager_->CreateTab(entry.id, cfg, cb);
}

void UI::ConvertTabToUltralight(TabEntry& entry, const std::string& url) {
    drm_manager_->DestroyTab(entry.id);
    entry.is_drm = false;
    entry.url = url;

    uint32_t top_y = ChromeHeightPx();
    uint32_t content_h = window_->height() > top_y ? (window_->height() - top_y) : 400;
    const auto& s = settings_store_->settings();
    entry.ul_tab = std::make_unique<Tab>(
        this, entry.id, window_->width(), content_h, 0, static_cast<int>(top_y),
        s.use_custom_user_agent ? s.custom_user_agent : "",
        s.enable_javascript, s.hardware_acceleration);
    entry.ul_tab->LoadURL(url);
}

void UI::NavigateTab(uint64_t id, const std::string& raw_input) {
    std::string url = util::NormalizeUrl(raw_input, settings_store_->settings().default_search_engine);
    for (auto& t : tabs_) {
        if (t->id != id) continue;
        bool needs_drm = drm_settings_->IsDRMRequired(url);
        if (needs_drm && !t->is_drm) {
            ConvertTabToDrm(*t, url);
        } else if (!needs_drm && t->is_drm) {
            ConvertTabToUltralight(*t, url);
        } else if (t->is_drm) {
            if (auto* dt = drm_manager_->GetTab(id)) dt->LoadURL(url);
        } else if (t->ul_tab) {
            t->ul_tab->LoadURL(url);
        }
        t->url = url;
        if (settings_store_->settings().ai_auto_group_tabs) {
            t->workspace_id = WorkspaceManager::ClassifyUrlWorkspace(url, t->title);
            workspaces_->AssignTabToWorkspace(id, t->workspace_id);
        }
        omnibox_->RecordVisit(url, t->title);
        break;
    }
    LayoutViews();
    PushStateToChrome();
}

void UI::ToggleSplitView(uint64_t secondary_tab_id) {
    if (split_view_active_ && secondary_tab_id == 0) {
        split_view_active_ = false;
        split_tab_id_ = 0;
    } else {
        if (secondary_tab_id != 0 && secondary_tab_id != active_tab_id_) {
            split_tab_id_ = secondary_tab_id;
        } else {
            // Pick another open tab or create a fresh companion tab
            uint64_t other = 0;
            for (const auto& t : tabs_) {
                if (t->id != active_tab_id_) { other = t->id; break; }
            }
            if (other == 0) other = CreateTab("file:///pages/homepage.html", false);
            split_tab_id_ = other;
        }
        split_view_active_ = true;
    }
    LayoutViews();
    PushStateToChrome();
}

void UI::SetChromeExpanded(bool expanded) {
    if (chrome_expanded_ == expanded) return;
    chrome_expanded_ = expanded;
    LayoutViews();
}

void UI::LayoutViews() {
    if (!window_) return;
    uint32_t w = window_->width();
    uint32_t h = window_->height();
    uint32_t top_y = ChromeHeightPx();
    uint32_t content_h = h > top_y ? (h - top_y) : 1;

    if (chrome_overlay_) {
        chrome_overlay_->MoveTo(0, 0);
        chrome_overlay_->Resize(w, chrome_expanded_ ? h : top_y);
        chrome_overlay_->Show();
        if (chrome_expanded_) chrome_overlay_->Focus();
    }

    // Hide inactive overlays; keep active Ultralight tab(s) VISIBLE underneath transparent chrome_overlay_
    // so hovering tabs or opening dropdowns NEVER blanks or flickers the page!
    drm_manager_->HideAll();
    for (auto& t : tabs_) {
        bool keep_visible = (t->id == active_tab_id_) || (split_view_active_ && t->id == split_tab_id_);
        if (t->ul_tab && !keep_visible) t->ul_tab->Hide();
    }

    bool vertical_split = settings_store_->settings().split_view_vertical || (w < h);

    auto place_tab = [&](uint64_t tid, int x, int y, uint32_t tw, uint32_t th) {
        for (auto& t : tabs_) {
            if (t->id != tid) continue;
            if (t->is_drm) {
                if (!chrome_expanded_) {
                    if (auto* dt = drm_manager_->GetTab(tid)) {
                        dt->Resize(tw, th, x, y);
                        dt->Show();
                    }
                }
            } else if (t->ul_tab) {
                t->ul_tab->MoveTo(x, y);
                t->ul_tab->Resize(tw, th);
                t->ul_tab->Show();
                if (chrome_expanded_ && chrome_overlay_) {
                    chrome_overlay_->Focus();
                }
            }
            break;
        }
    };

    if (split_view_active_ && split_tab_id_ != 0 && split_tab_id_ != active_tab_id_) {
        if (vertical_split) {
            uint32_t h1 = content_h / 2;
            uint32_t h2 = content_h - h1;
            place_tab(active_tab_id_, 0, static_cast<int>(top_y), w, h1);
            place_tab(split_tab_id_, 0, static_cast<int>(top_y + h1), w, h2);
        } else {
            uint32_t w1 = w / 2;
            uint32_t w2 = w - w1;
            place_tab(active_tab_id_, 0, static_cast<int>(top_y), w1, content_h);
            place_tab(split_tab_id_, static_cast<int>(w1), static_cast<int>(top_y), w2, content_h);
        }
    } else if (active_tab_id_ != 0) {
        place_tab(active_tab_id_, 0, static_cast<int>(top_y), w, content_h);
    }
}

void UI::NotifyTabChanged(uint64_t id) {
    for (auto& t : tabs_) {
        if (t->id == id && t->ul_tab) {
            t->title = t->ul_tab->title();
            t->url = t->ul_tab->url();
            t->is_loading = t->ul_tab->is_loading();
            if (auto v = t->ul_tab->view()) {
                t->can_go_back = v->CanGoBack();
                t->can_go_forward = v->CanGoForward();
            }
            break;
        }
    }
    PushStateToChrome();
}

void UI::OnTabUrlUpdated(uint64_t id, const std::string& url, const std::string& title) {
    omnibox_->RecordVisit(url, title);
    NotifyTabChanged(id);
}

void UI::OnClose(ultralight::Window*) {
    if (ultralight::App::instance()) ultralight::App::instance()->Quit();
}

void UI::OnResize(ultralight::Window*, uint32_t, uint32_t) {
    LayoutViews();
    PushStateToChrome();
}

bool UI::OnKeyEvent(const ultralight::KeyEvent& evt) {
    if (evt.type == ultralight::KeyEvent::kType_RawKeyDown) {
        bool ctrl = (evt.modifiers & ultralight::KeyEvent::kMod_CtrlKey) != 0;
        bool shift = (evt.modifiers & ultralight::KeyEvent::kMod_ShiftKey) != 0;
        if (ctrl && shift && evt.virtual_key_code == 0x50) { // Ctrl+Shift+P -> Command Palette
            if (chrome_overlay_ && chrome_overlay_->view()) {
                chrome_overlay_->view()->EvaluateScript("window.__openCommandPalette && window.__openCommandPalette();");
            }
            return false;
        }
        if (ctrl && evt.virtual_key_code == 0x4B) { // Ctrl+K -> Command Palette
            if (chrome_overlay_ && chrome_overlay_->view()) {
                chrome_overlay_->view()->EvaluateScript("window.__openCommandPalette && window.__openCommandPalette();");
            }
            return false;
        }
        if (ctrl && evt.virtual_key_code == 0x54) { // Ctrl+T -> New Tab
            CreateTab("file:///pages/homepage.html", true);
            return false;
        }
        if (ctrl && evt.virtual_key_code == 0x57) { // Ctrl+W -> Close Tab
            CloseTab(active_tab_id_);
            return false;
        }
        if (ctrl && evt.virtual_key_code == 0xC0) { // Ctrl+~ -> Terminal Panel
            if (chrome_overlay_ && chrome_overlay_->view()) {
                chrome_overlay_->view()->EvaluateScript("window.__togglePanel && window.__togglePanel('terminal');");
            }
            return false;
        }
    }
    return true;
}

bool UI::OnScrollEvent(const ultralight::ScrollEvent&) {
    // Ensure smooth scrolling reaches the active page when no chrome modal is expanded
    if (!chrome_expanded_ && active_tab_id_ != 0) {
        for (auto& t : tabs_) {
            if (t->id == active_tab_id_ && t->ul_tab && !t->is_drm) {
                t->ul_tab->Show();
                break;
            }
        }
    }
    return true;
}

void UI::OnChangeCursor(ultralight::View*, ultralight::Cursor cursor) {
    if (window_) window_->SetCursor(cursor);
}

void UI::OnDOMReady(ultralight::View* caller, uint64_t, bool is_main_frame, const ultralight::String&) {
    if (!is_main_frame || !caller) return;
    BindChromeBridge(caller);
    chrome_ready_ = true;
    PushStateToChrome();
}

void UI::BindChromeBridge(ultralight::View* view) {
    auto ctx = view->LockJSContext();
    ultralight::SetJSContext(ctx->ctx());
    ultralight::JSObject global = ultralight::JSGlobalObject();
    ultralight::JSObject ulb;

    ulb["windowMinimize"] = BindJSCallback(&UI::JS_WindowMinimize);
    ulb["windowMaximize"] = BindJSCallback(&UI::JS_WindowMaximize);
    ulb["windowClose"] = BindJSCallback(&UI::JS_WindowClose);
    ulb["windowDrag"] = BindJSCallback(&UI::JS_WindowDrag);

    ulb["newTab"] = BindJSCallback(&UI::JS_NewTab);
    ulb["closeTab"] = BindJSCallback(&UI::JS_CloseTab);
    ulb["activateTab"] = BindJSCallback(&UI::JS_ActivateTab);
    ulb["navigate"] = BindJSCallback(&UI::JS_Navigate);
    ulb["back"] = BindJSCallback(&UI::JS_Back);
    ulb["forward"] = BindJSCallback(&UI::JS_Forward);
    ulb["reload"] = BindJSCallback(&UI::JS_Reload);
    ulb["stop"] = BindJSCallback(&UI::JS_Stop);
    ulb["toggleSplitView"] = BindJSCallback(&UI::JS_ToggleSplitView);
    ulb["setChromeExpanded"] = BindJSCallback(&UI::JS_SetChromeExpanded);
    ulb["hibernateInactive"] = BindJSCallback(&UI::JS_HibernateInactive);
    ulb["hibernateTab"] = BindJSCallback(&UI::JS_HibernateTab);
    ulb["openChromePanel"] = BindJSCallback(&UI::JS_OpenChromePanel);

    ulb["getFullState"] = BindJSCallbackWithRetval(&UI::JS_GetFullState);
    ulb["getSuggestions"] = BindJSCallbackWithRetval(&UI::JS_GetSuggestions);
    ulb["getTelemetry"] = BindJSCallbackWithRetval(&UI::JS_GetTelemetry);

    ulb["setWorkspace"] = BindJSCallback(&UI::JS_SetWorkspace);
    ulb["createWorkspace"] = BindJSCallback(&UI::JS_CreateWorkspace);
    ulb["aiAutoGroupTabs"] = BindJSCallback(&UI::JS_AiAutoGroupTabs);
    ulb["exportSyncBundle"] = BindJSCallbackWithRetval(&UI::JS_ExportSyncBundle);

    ulb["getSettings"] = BindJSCallbackWithRetval(&UI::JS_GetSettings);
    ulb["updateSetting"] = BindJSCallback(&UI::JS_UpdateSetting);
    ulb["toggleBookmark"] = BindJSCallbackWithRetval(&UI::JS_ToggleBookmark);
    ulb["getBookmarks"] = BindJSCallbackWithRetval(&UI::JS_GetBookmarks);
    ulb["getDownloads"] = BindJSCallbackWithRetval(&UI::JS_GetDownloads);
    ulb["downloadAction"] = BindJSCallback(&UI::JS_DownloadAction);

    ulb["getPrivacyStats"] = BindJSCallbackWithRetval(&UI::JS_GetPrivacyStats);
    ulb["toggleAdblock"] = BindJSCallback(&UI::JS_ToggleAdblock);
    ulb["getVpnStatus"] = BindJSCallbackWithRetval(&UI::JS_GetVpnStatus);
    ulb["vpnAction"] = BindJSCallbackWithRetval(&UI::JS_VpnAction);
    ulb["getDrmStatus"] = BindJSCallbackWithRetval(&UI::JS_GetDrmStatus);

    ulb["getExtensions"] = BindJSCallbackWithRetval(&UI::JS_GetExtensions);
    ulb["extensionAction"] = BindJSCallbackWithRetval(&UI::JS_ExtensionAction);

    ulb["runTerminal"] = BindJSCallbackWithRetval(&UI::JS_RunTerminal);
    ulb["detectChromiumBrowsers"] = BindJSCallbackWithRetval(&UI::JS_DetectChromiumBrowsers);
    ulb["importChromiumData"] = BindJSCallbackWithRetval(&UI::JS_ImportChromiumData);

    ulb["getBuildMatrix"] = BindJSCallbackWithRetval(&UI::JS_GetBuildMatrix);
    ulb["buildAction"] = BindJSCallbackWithRetval(&UI::JS_BuildAction);

    global["ulb"] = JSValue(static_cast<JSValueRef>(ulb));
}

void UI::BindHomepageBridge(ultralight::View* view) {
    auto ctx = view->LockJSContext();
    ultralight::SetJSContext(ctx->ctx());
    ultralight::JSObject global = ultralight::JSGlobalObject();
    ultralight::JSObject home;
    home["navigate"] = BindJSCallback(&UI::JS_Navigate);
    home["getSuggestions"] = BindJSCallbackWithRetval(&UI::JS_GetSuggestions);
    home["getTelemetry"] = BindJSCallbackWithRetval(&UI::JS_GetTelemetry);
    home["getBookmarks"] = BindJSCallbackWithRetval(&UI::JS_GetBookmarks);
    home["getSettings"] = BindJSCallbackWithRetval(&UI::JS_GetSettings);
    home["updateSetting"] = BindJSCallback(&UI::JS_UpdateSetting);
    home["openPanel"] = BindJSCallback(&UI::JS_OpenChromePanel);
    home["newTab"] = BindJSCallback(&UI::JS_NewTab);
    global["ulbHome"] = JSValue(static_cast<JSValueRef>(home));
}

std::string UI::BuildTabsStateJson() const {
    std::ostringstream o;
    o << "{\"activeTabId\":" << active_tab_id_
      << ",\"splitViewActive\":" << (split_view_active_ ? "true" : "false")
      << ",\"splitTabId\":" << split_tab_id_
      << ",\"windowWidth\":" << (window_ ? window_->width() : 1280)
      << ",\"windowHeight\":" << (window_ ? window_->height() : 820)
      << ",\"version\":\"" << util::EscapeJson(kAppVersion) << "\""
      << ",\"tabs\":[";
    for (size_t i = 0; i < tabs_.size(); ++i) {
        if (i > 0) o << ",";
        const auto& t = tabs_[i];
        std::string summary = t->ul_tab ? t->ul_tab->preview_summary() : "Hardware DRM Protected Media Stream";
        std::string color = t->ul_tab ? t->ul_tab->preview_color() : "#f59e0b";
        std::string img = t->ul_tab ? t->ul_tab->preview_image() : "";
        bool hibernated = t->ul_tab ? t->ul_tab->IsHibernated() : false;
        o << "{"
          << "\"id\":" << t->id << ","
          << "\"title\":\"" << util::EscapeJson(t->title) << "\","
          << "\"url\":\"" << util::EscapeJson(t->url) << "\","
          << "\"host\":\"" << util::EscapeJson(util::ExtractHost(t->url)) << "\","
          << "\"workspaceId\":\"" << util::EscapeJson(t->workspace_id) << "\","
          << "\"isDrm\":" << (t->is_drm ? "true" : "false") << ","
          << "\"isLoading\":" << (t->is_loading ? "true" : "false") << ","
          << "\"hibernated\":" << (hibernated ? "true" : "false") << ","
          << "\"canGoBack\":" << (t->can_go_back ? "true" : "false") << ","
          << "\"canGoForward\":" << (t->can_go_forward ? "true" : "false") << ","
          << "\"bookmarked\":" << (bookmarks_->IsBookmarked(t->url) ? "true" : "false") << ","
          << "\"previewSummary\":\"" << util::EscapeJson(summary) << "\","
          << "\"previewColor\":\"" << util::EscapeJson(color) << "\","
          << "\"previewImage\":\"" << util::EscapeJson(img) << "\""
          << "}";
    }
    o << "],\"workspaces\":" << workspaces_->ToJson()
      << ",\"telemetry\":" << BuildTelemetryJson()
      << ",\"settings\":" << settings_store_->ToJson()
      << "}";
    return o.str();
}

std::string UI::BuildTelemetryJson() const {
    std::ostringstream o;
    o << "{"
      << "\"memoryMB\":" << static_cast<int>(std::round(util::GetProcessMemoryMB())) << ","
      << "\"blockedCount\":" << (adblocker_ ? adblocker_->TotalBlocked() : 0) << ","
      << "\"vpnConnected\":" << (vpn_->IsConnected() ? "true" : "false") << ","
      << "\"tabCount\":" << tabs_.size() << ","
      << "\"version\":\"" << util::EscapeJson(kAppVersion) << "\","
      << "\"platform\":\"" << util::EscapeJson(kPlatformLabel) << "\","
      << "\"engine\":\"Ultralight Pure-GPU\""
      << "}";
    return o.str();
}

void UI::PushStateToChrome() {
    if (!chrome_ready_ || !chrome_overlay_ || !chrome_overlay_->view()) return;
    std::string state = BuildTabsStateJson();
    std::string script = "window.__onNativeState && window.__onNativeState(" + state + ");";
    chrome_overlay_->view()->EvaluateScript(ultralight::String(script.c_str()));
}

void UI::ApplyWindowTheme() {
    LayoutViews();
    PushStateToChrome();
}

// --- Native Window Controls ---
void UI::JS_WindowMinimize(const ultralight::JSObject&, const ultralight::JSArgs&) {
#if defined(_WIN32)
    if (HWND hwnd = static_cast<HWND>(window_->native_handle())) ShowWindow(hwnd, SW_MINIMIZE);
#endif
}

void UI::JS_WindowMaximize(const ultralight::JSObject&, const ultralight::JSArgs&) {
#if defined(_WIN32)
    if (HWND hwnd = static_cast<HWND>(window_->native_handle())) {
        ShowWindow(hwnd, IsZoomed(hwnd) ? SW_RESTORE : SW_MAXIMIZE);
    }
#endif
}

void UI::JS_WindowClose(const ultralight::JSObject&, const ultralight::JSArgs&) {
    if (window_) window_->Close();
}

void UI::JS_WindowDrag(const ultralight::JSObject&, const ultralight::JSArgs&) {
#if defined(_WIN32)
    if (HWND hwnd = static_cast<HWND>(window_->native_handle())) {
        ReleaseCapture();
        SendMessageW(hwnd, WM_NCLBUTTONDOWN, HTCAPTION, 0);
    }
#endif
}

// --- Tab & Navigation Callbacks ---
void UI::JS_NewTab(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string url = args.size() > 0 ? ArgToStdString(args, 0) : "file:///pages/homepage.html";
    CreateTab(url, true);
}

void UI::JS_CloseTab(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    uint64_t id = args.size() > 0 ? ArgToUint64(args, 0) : active_tab_id_;
    CloseTab(id);
}

void UI::JS_ActivateTab(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    if (args.size() > 0) ActivateTab(ArgToUint64(args, 0));
}

void UI::JS_Navigate(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string raw = ArgToStdString(args, 0);
    uint64_t tid = args.size() > 1 ? ArgToUint64(args, 1) : active_tab_id_;
    if (tid == 0) tid = active_tab_id_;
    NavigateTab(tid, raw);
}

void UI::JS_Back(const ultralight::JSObject&, const ultralight::JSArgs&) {
    for (auto& t : tabs_) {
        if (t->id != active_tab_id_) continue;
        if (t->is_drm) { if (auto* dt = drm_manager_->GetTab(t->id)) dt->GoBack(); }
        else if (t->ul_tab && t->ul_tab->view()) t->ul_tab->view()->GoBack();
    }
}

void UI::JS_Forward(const ultralight::JSObject&, const ultralight::JSArgs&) {
    for (auto& t : tabs_) {
        if (t->id != active_tab_id_) continue;
        if (t->is_drm) { if (auto* dt = drm_manager_->GetTab(t->id)) dt->GoForward(); }
        else if (t->ul_tab && t->ul_tab->view()) t->ul_tab->view()->GoForward();
    }
}

void UI::JS_Reload(const ultralight::JSObject&, const ultralight::JSArgs&) {
    for (auto& t : tabs_) {
        if (t->id != active_tab_id_) continue;
        if (t->is_drm) { if (auto* dt = drm_manager_->GetTab(t->id)) dt->Reload(); }
        else if (t->ul_tab && t->ul_tab->view()) t->ul_tab->view()->Reload();
    }
}

void UI::JS_Stop(const ultralight::JSObject&, const ultralight::JSArgs&) {
    for (auto& t : tabs_) {
        if (t->id != active_tab_id_) continue;
        if (t->is_drm) { if (auto* dt = drm_manager_->GetTab(t->id)) dt->Stop(); }
        else if (t->ul_tab && t->ul_tab->view()) t->ul_tab->view()->Stop();
    }
}

void UI::JS_ToggleSplitView(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    uint64_t sec = args.size() > 0 ? ArgToUint64(args, 0) : 0;
    ToggleSplitView(sec);
}

void UI::JS_SetChromeExpanded(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    bool exp = args.size() > 0 && args[0].ToBoolean();
    SetChromeExpanded(exp);
}

void UI::JS_HibernateInactive(const ultralight::JSObject&, const ultralight::JSArgs&) {
    drm_manager_->SuspendInactive(active_tab_id_);
    for (auto& t : tabs_) {
        if (t->id != active_tab_id_ && t->id != split_tab_id_ && t->ul_tab) {
            t->ul_tab->Hibernate();
        }
    }
    PushStateToChrome();
}

void UI::JS_HibernateTab(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    uint64_t tid = ArgToUint64(args, 0);
    for (auto& t : tabs_) {
        if (t->id == tid) {
            if (t->is_drm) {
                if (auto* dt = drm_manager_->GetTab(tid)) dt->Suspend();
            } else if (t->ul_tab) {
                t->ul_tab->Hibernate();
            }
            break;
        }
    }
    PushStateToChrome();
}

void UI::JS_OpenChromePanel(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string panel = ArgToStdString(args, 0);
    if (chrome_overlay_ && chrome_overlay_->view() && !panel.empty()) {
        std::string js = "window.__openNamedPanel && window.__openNamedPanel('" + util::EscapeJsLiteral(panel) + "');";
        chrome_overlay_->view()->EvaluateScript(ultralight::String(js.c_str()));
    }
}

ultralight::JSValue UI::JS_GetFullState(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(BuildTabsStateJson().c_str());
}

ultralight::JSValue UI::JS_GetSuggestions(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string q = ArgToStdString(args, 0);
    std::vector<OpenTabHint> hints;
    hints.reserve(tabs_.size());
    for (const auto& t : tabs_) {
        hints.push_back(OpenTabHint{
            t->id, t->title, t->url, t->is_drm,
            t->ul_tab ? t->ul_tab->preview_summary() : "DRM Protected Media"
        });
    }
    auto items = omnibox_->Query(q, hints, bookmarks_->AsPairs(), settings_store_->settings().default_search_engine, 8);
    return ultralight::JSValue(OmniboxEngine::SuggestionsToJson(items).c_str());
}

ultralight::JSValue UI::JS_GetTelemetry(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(BuildTelemetryJson().c_str());
}

void UI::JS_SetWorkspace(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    workspaces_->SetActiveWorkspace(ArgToStdString(args, 0));
    PushStateToChrome();
}

void UI::JS_CreateWorkspace(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string name = ArgToStdString(args, 0);
    std::string color = args.size() > 1 ? ArgToStdString(args, 1) : "#8b5cf6";
    std::string id = workspaces_->CreateWorkspace(name, color);
    workspaces_->SetActiveWorkspace(id);
    PushStateToChrome();
}

void UI::JS_AiAutoGroupTabs(const ultralight::JSObject&, const ultralight::JSArgs&) {
    for (auto& t : tabs_) {
        t->workspace_id = WorkspaceManager::ClassifyUrlWorkspace(t->url, t->title);
        workspaces_->AssignTabToWorkspace(t->id, t->workspace_id);
    }
    PushStateToChrome();
}

ultralight::JSValue UI::JS_ExportSyncBundle(const ultralight::JSObject&, const ultralight::JSArgs&) {
    auto out_path = util::GetUserDataDir() / "ultralight-sync-bundle.json";
    bool ok = workspaces_->ExportLocalSyncBundle(out_path);
    std::string res = "{\"ok\":" + std::string(ok ? "true" : "false") + ",\"path\":\"" + util::EscapeJson(out_path.string()) + "\"}";
    return ultralight::JSValue(res.c_str());
}

ultralight::JSValue UI::JS_GetSettings(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(settings_store_->ToJson().c_str());
}

void UI::JS_UpdateSetting(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string key = ArgToStdString(args, 0);
    std::string val = ArgToStdString(args, 1);
    if (settings_store_->UpdateKeyValue(key, val)) {
        settings_store_->Save();
        if (key == "enable_adblock" && adblocker_) adblocker_->SetEnabled(settings_store_->settings().enable_adblock);
        if (key == "enable_drm_webview") drm_settings_->SetEnabled(settings_store_->settings().enable_drm_webview);
        ApplyWindowTheme();
    }
}

ultralight::JSValue UI::JS_ToggleBookmark(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string url = ArgToStdString(args, 0);
    std::string title = ArgToStdString(args, 1);
    bool added = false;
    if (bookmarks_->IsBookmarked(url)) {
        bookmarks_->RemoveByUrl(url);
    } else {
        bookmarks_->Add(url, title);
        added = true;
    }
    PushStateToChrome();
    return ultralight::JSValue(added);
}

ultralight::JSValue UI::JS_GetBookmarks(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(bookmarks_->ToJson().c_str());
}

ultralight::JSValue UI::JS_GetDownloads(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(download_manager_->GetDownloadsJson().c_str());
}

void UI::JS_DownloadAction(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string act = ArgToStdString(args, 0);
    uint64_t id = args.size() > 1 ? ArgToUint64(args, 1) : 0;
    if (act == "open") download_manager_->OpenDownload(static_cast<DownloadManager::DownloadId>(id));
    else if (act == "reveal") download_manager_->RevealDownload(static_cast<DownloadManager::DownloadId>(id));
    else if (act == "cancel") download_manager_->CancelDownload(static_cast<DownloadManager::DownloadId>(id));
    else if (act == "remove") download_manager_->RemoveDownload(static_cast<DownloadManager::DownloadId>(id));
    else if (act == "clear") download_manager_->ClearFinished();
}

ultralight::JSValue UI::JS_GetPrivacyStats(const ultralight::JSObject&, const ultralight::JSArgs&) {
    std::string j = adblocker_ ? adblocker_->GetPrivacyDashboardJson() : "{}";
    return ultralight::JSValue(j.c_str());
}

void UI::JS_ToggleAdblock(const ultralight::JSObject&, const ultralight::JSArgs&) {
    if (!adblocker_) return;
    bool next = !adblocker_->IsEnabled();
    adblocker_->SetEnabled(next);
    settings_store_->settings().enable_adblock = next;
    settings_store_->Save();
    PushStateToChrome();
}

ultralight::JSValue UI::JS_GetVpnStatus(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(vpn_->GetStatusJson().c_str());
}

ultralight::JSValue UI::JS_VpnAction(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string act = ArgToStdString(args, 0);
    std::string arg = args.size() > 1 ? ArgToStdString(args, 1) : "";
    if (act == "toggle") vpn_->Toggle();
    else if (act == "connect") vpn_->Connect(arg);
    else if (act == "disconnect") vpn_->Disconnect();
    else if (act == "killswitch") vpn_->SetKillSwitch(arg == "true" || arg == "1");
    else if (act == "doh") vpn_->SetDnsOverHttps(arg == "true" || arg == "1");
    else if (act == "webrtc") vpn_->SetWebRtcGuard(arg == "true" || arg == "1");
    settings_store_->settings().vpn_enabled = vpn_->IsConnected();
    PushStateToChrome();
    return ultralight::JSValue(vpn_->GetStatusJson().c_str());
}

ultralight::JSValue UI::JS_GetDrmStatus(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(drm_manager_->GetStatusJson().c_str());
}

ultralight::JSValue UI::JS_GetExtensions(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(extension_manager_->ToJson().c_str());
}

ultralight::JSValue UI::JS_ExtensionAction(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string act = ArgToStdString(args, 0);
    std::string id = args.size() > 1 ? ArgToStdString(args, 1) : "";
    if (act == "install") extension_manager_->InstallFromMarketplace(id, true);
    else if (act == "approve") extension_manager_->ApprovePermissions(id);
    else if (act == "enable") extension_manager_->SetEnabled(id, true);
    else if (act == "disable") extension_manager_->SetEnabled(id, false);
    else if (act == "uninstall") extension_manager_->Uninstall(id);
    return ultralight::JSValue(extension_manager_->ToJson().c_str());
}

ultralight::JSValue UI::JS_RunTerminal(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string cmd = ArgToStdString(args, 0);
    return ultralight::JSValue(terminal_->ExecuteToJson(cmd).c_str());
}

ultralight::JSValue UI::JS_DetectChromiumBrowsers(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(ChromiumImporter::DetectBrowsersJson().c_str());
}

ultralight::JSValue UI::JS_ImportChromiumData(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string browser_id = args.size() > 0 ? ArgToStdString(args, 0) : "all";
    ChromiumImportOptions opts;
    if (args.size() > 1) opts.bookmarks = args[1].ToBoolean();
    if (args.size() > 2) opts.history = args[2].ToBoolean();
    if (args.size() > 3) opts.extensions = args[3].ToBoolean();
    if (args.size() > 4) opts.preferences = args[4].ToBoolean();

    auto res = ChromiumImporter::ImportFromBrowser(browser_id, opts, *bookmarks_, *omnibox_, *settings_store_);
    PushStateToChrome();
    return ultralight::JSValue(ChromiumImporter::ResultToJson(res).c_str());
}

ultralight::JSValue UI::JS_GetBuildMatrix(const ultralight::JSObject&, const ultralight::JSArgs&) {
    return ultralight::JSValue(build_manager_->GetBuildMatrixJson().c_str());
}

ultralight::JSValue UI::JS_BuildAction(const ultralight::JSObject&, const ultralight::JSArgs& args) {
    std::string act = ArgToStdString(args, 0);
    std::string target = args.size() > 1 ? ArgToStdString(args, 1) : "windows-x64";
    if (act == "reveal" || act == "download") {
        bool ok = build_manager_->OpenOrRevealArtifact(target);
        std::string res = "{\"ok\":" + std::string(ok ? "true" : "false") + ",\"target\":\"" + util::EscapeJson(target) + "\"}";
        return ultralight::JSValue(res.c_str());
    }
    return ultralight::JSValue(build_manager_->TriggerBuild(target).c_str());
}

} // namespace ulb
