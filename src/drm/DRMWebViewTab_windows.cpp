#include "drm/DRMWebViewTab.h"
#include "core/Utils.h"

#if defined(_WIN32)
#include <windows.h>
#include <shlobj.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <vector>

#if defined(__has_include)
  #if __has_include(<WebView2.h>)
    #define ULB_HAS_WEBVIEW2 1
  #else
    #define ULB_HAS_WEBVIEW2 0
  #endif
#else
  #define ULB_HAS_WEBVIEW2 0
#endif

#if ULB_HAS_WEBVIEW2
#include <wrl.h>
#include <wrl/event.h>
#include <WebView2.h>
#endif

namespace ulb::drm {

#if ULB_HAS_WEBVIEW2
namespace {

static std::mutex g_env_mtx;
static Microsoft::WRL::ComPtr<ICoreWebView2Environment> g_shared_env;
static bool g_env_creating = false;
static std::vector<std::function<void(ICoreWebView2Environment*)>> g_pending_env_waiters;
static const wchar_t* kHostClassName = L"UltralightDRMHostV3";
static std::once_flag g_host_class_once;

void RegisterHostWindowClass() {
    std::call_once(g_host_class_once, []() {
        WNDCLASSEXW wc{};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = DefWindowProcW;
        wc.hInstance = GetModuleHandleW(nullptr);
        wc.hbrBackground = CreateSolidBrush(RGB(11, 10, 18));
        wc.lpszClassName = kHostClassName;
        RegisterClassExW(&wc);
    });
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (len <= 0) return {};
    std::wstring out(static_cast<size_t>(len), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), len);
    if (!out.empty() && out.back() == L'\0') out.pop_back();
    return out;
}

std::string WideToUtf8(const std::wstring& s) {
    if (s.empty()) return {};
    int len = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, nullptr, 0, nullptr, nullptr);
    if (len <= 0) return {};
    std::string out(static_cast<size_t>(len), '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, out.data(), len, nullptr, nullptr);
    if (!out.empty() && out.back() == '\0') out.pop_back();
    return out;
}

void AcquireSharedEnvironment(std::function<void(ICoreWebView2Environment*)> cb) {
    Microsoft::WRL::ComPtr<ICoreWebView2Environment> existing;
    bool start_create = false;
    {
        std::lock_guard<std::mutex> lock(g_env_mtx);
        if (g_shared_env) {
            existing = g_shared_env;
        } else {
            g_pending_env_waiters.push_back(std::move(cb));
            if (!g_env_creating) {
                g_env_creating = true;
                start_create = true;
            }
        }
    }
    if (existing) {
        cb(existing.Get());
        return;
    }
    if (!start_create) return;

    auto user_dir = (util::GetUserDataDir() / "WebView2DRM").wstring();
    CreateCoreWebView2EnvironmentWithOptions(
        nullptr, user_dir.c_str(), nullptr,
        Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2EnvironmentCompletedHandler>(
            [](HRESULT hr, ICoreWebView2Environment* env) -> HRESULT {
                std::vector<std::function<void(ICoreWebView2Environment*)>> waiters;
                {
                    std::lock_guard<std::mutex> lock(g_env_mtx);
                    if (SUCCEEDED(hr) && env) g_shared_env = env;
                    g_env_creating = false;
                    waiters.swap(g_pending_env_waiters);
                }
                for (auto& w : waiters) {
                    if (w) w(g_shared_env.Get());
                }
                return S_OK;
            }).Get());
}

} // namespace

class DRMWebViewTabWindows final : public DRMWebViewTab {
public:
    DRMWebViewTabWindows(uint64_t id, const DRMWebViewConfig& config, const DRMWebViewCallbacks& callbacks)
        : DRMWebViewTab(id, config, callbacks),
          alive_(std::make_shared<std::atomic<bool>>(true)),
          parent_hwnd_(static_cast<HWND>(config.parent_window)),
          current_url_(config.initial_url),
          pending_url_(config.initial_url) {
        RegisterHostWindowClass();
        if (parent_hwnd_) {
            host_hwnd_ = CreateWindowExW(
                0, kHostClassName, L"",
                WS_CHILD | WS_CLIPCHILDREN | WS_CLIPSIBLINGS,
                config_.offset_x, config_.offset_y,
                static_cast<int>(config_.width), static_cast<int>(config_.height),
                parent_hwnd_, nullptr, GetModuleHandleW(nullptr), nullptr);
        }

        auto alive_guard = alive_;
        AcquireSharedEnvironment([this, alive_guard](ICoreWebView2Environment* env) {
            if (!alive_guard->load(std::memory_order_acquire)) return;
            if (!env || !host_hwnd_) {
                if (callbacks_.on_error) callbacks_.on_error(id_, "WebView2 runtime unavailable on this system.");
                return;
            }
            CreateController(env);
        });
    }

    ~DRMWebViewTabWindows() override {
        Close();
    }

    void LoadURL(const std::string& url) override {
        current_url_ = url;
        pending_url_ = url;
        if (webview_) {
            if (suspended_) Resume();
            webview_->Navigate(Utf8ToWide(url).c_str());
        } else if (callbacks_.on_loading_changed) {
            callbacks_.on_loading_changed(id_, true);
        }
    }

    void GoBack() override {
        if (webview_ && can_go_back_) webview_->GoBack();
    }

    void GoForward() override {
        if (webview_ && can_go_forward_) webview_->GoForward();
    }

    void Reload() override {
        if (webview_) webview_->Reload();
    }

    void Stop() override {
        if (webview_) webview_->Stop();
    }

    void Resize(uint32_t width, uint32_t height, int32_t offset_x, int32_t offset_y) override {
        config_.width = width;
        config_.height = height;
        config_.offset_x = offset_x;
        config_.offset_y = offset_y;
        if (host_hwnd_) {
            SetWindowPos(host_hwnd_, HWND_TOP, offset_x, offset_y,
                         static_cast<int>(width), static_cast<int>(height),
                         SWP_NOACTIVATE);
        }
        if (controller_) {
            RECT rc{0, 0, static_cast<LONG>(width), static_cast<LONG>(height)};
            controller_->put_Bounds(rc);
        }
    }

    void Show() override {
        desired_visible_ = true;
        if (suspended_) Resume();
        if (host_hwnd_) {
            SetWindowPos(host_hwnd_, HWND_TOP, config_.offset_x, config_.offset_y,
                         static_cast<int>(config_.width), static_cast<int>(config_.height),
                         SWP_SHOWWINDOW | SWP_NOACTIVATE);
        }
        if (controller_) {
            RECT rc{0, 0, static_cast<LONG>(config_.width), static_cast<LONG>(config_.height)};
            controller_->put_Bounds(rc);
            controller_->put_IsVisible(TRUE);
        }
    }

    void Hide() override {
        desired_visible_ = false;
        if (controller_) {
            controller_->put_IsVisible(FALSE);
        }
        if (host_hwnd_) {
            ShowWindow(host_hwnd_, SW_HIDE);
        }
        if (parent_hwnd_) {
            SetFocus(parent_hwnd_);
        }
    }

    void Suspend() override {
        if (!webview_ || suspended_) return;
        Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
        if (SUCCEEDED(webview_.As(&wv3)) && wv3) {
            Hide();
            auto alive_guard = alive_;
            wv3->TrySuspend(
                Microsoft::WRL::Callback<ICoreWebView2TrySuspendCompletedHandler>(
                    [this, alive_guard](HRESULT hr, BOOL ok) -> HRESULT {
                        if (alive_guard->load(std::memory_order_acquire) && SUCCEEDED(hr) && ok) {
                            suspended_ = true;
                        }
                        return S_OK;
                    }).Get());
        }
    }

    void Resume() override {
        if (!webview_ || !suspended_) return;
        Microsoft::WRL::ComPtr<ICoreWebView2_3> wv3;
        if (SUCCEEDED(webview_.As(&wv3)) && wv3) {
            if (SUCCEEDED(wv3->Resume())) {
                suspended_ = false;
            }
        }
    }

    void Close() override {
        alive_->store(false, std::memory_order_release);
        desired_visible_ = false;
        if (webview_) {
            if (title_reg_) webview_->remove_DocumentTitleChanged(title_tok_);
            if (source_reg_) webview_->remove_SourceChanged(source_tok_);
            if (nav_start_reg_) webview_->remove_NavigationStarting(nav_start_tok_);
            if (nav_done_reg_) webview_->remove_NavigationCompleted(nav_done_tok_);
            webview_->Navigate(L"about:blank");
            webview_.Reset();
        }
        if (controller_) {
            controller_->put_IsVisible(FALSE);
            controller_->Close();
            controller_.Reset();
        }
        if (host_hwnd_) {
            DestroyWindow(host_hwnd_);
            host_hwnd_ = nullptr;
        }
    }

    std::string GetTitle() const override { return current_title_; }
    std::string GetURL() const override { return current_url_; }
    bool CanGoBack() const override { return can_go_back_; }
    bool CanGoForward() const override { return can_go_forward_; }
    bool IsSuspended() const override { return suspended_; }

private:
    void CreateController(ICoreWebView2Environment* env) {
        auto alive_guard = alive_;
        env->CreateCoreWebView2Controller(
            host_hwnd_,
            Microsoft::WRL::Callback<ICoreWebView2CreateCoreWebView2ControllerCompletedHandler>(
                [this, alive_guard](HRESULT hr, ICoreWebView2Controller* ctrl) -> HRESULT {
                    if (!alive_guard->load(std::memory_order_acquire)) {
                        if (ctrl) ctrl->Close();
                        return S_OK;
                    }
                    if (FAILED(hr) || !ctrl) return hr;

                    controller_ = ctrl;
                    controller_->get_CoreWebView2(&webview_);
                    if (!webview_) return E_FAIL;

                    // Configure minimal clean DRM settings
                    Microsoft::WRL::ComPtr<ICoreWebView2Settings> settings;
                    if (SUCCEEDED(webview_->get_Settings(&settings)) && settings) {
                        settings->put_AreDefaultContextMenusEnabled(TRUE);
                        settings->put_AreDevToolsEnabled(TRUE);
                        settings->put_IsStatusBarEnabled(FALSE);
                        settings->put_IsZoomControlEnabled(TRUE);
                    }

                    RegisterEvents();

                    RECT rc{0, 0, static_cast<LONG>(config_.width), static_cast<LONG>(config_.height)};
                    controller_->put_Bounds(rc);
                    controller_->put_IsVisible(desired_visible_ ? TRUE : FALSE);
                    if (desired_visible_ && host_hwnd_) {
                        ShowWindow(host_hwnd_, SW_SHOWNOACTIVATE);
                    }

                    if (!pending_url_.empty()) {
                        webview_->Navigate(Utf8ToWide(pending_url_).c_str());
                    }
                    return S_OK;
                }).Get());
    }

    void RegisterEvents() {
        auto alive_guard = alive_;
        if (SUCCEEDED(webview_->add_DocumentTitleChanged(
                Microsoft::WRL::Callback<ICoreWebView2DocumentTitleChangedEventHandler>(
                    [this, alive_guard](ICoreWebView2* sender, IUnknown*) -> HRESULT {
                        if (!alive_guard->load(std::memory_order_acquire)) return S_OK;
                        LPWSTR raw = nullptr;
                        if (SUCCEEDED(sender->get_DocumentTitle(&raw)) && raw) {
                            current_title_ = WideToUtf8(raw);
                            CoTaskMemFree(raw);
                            if (callbacks_.on_title_changed) callbacks_.on_title_changed(id_, current_title_);
                        }
                        return S_OK;
                    }).Get(), &title_tok_))) {
            title_reg_ = true;
        }

        if (SUCCEEDED(webview_->add_SourceChanged(
                Microsoft::WRL::Callback<ICoreWebView2SourceChangedEventHandler>(
                    [this, alive_guard](ICoreWebView2* sender, ICoreWebView2SourceChangedEventArgs*) -> HRESULT {
                        if (!alive_guard->load(std::memory_order_acquire)) return S_OK;
                        LPWSTR raw = nullptr;
                        if (SUCCEEDED(sender->get_Source(&raw)) && raw) {
                            current_url_ = WideToUtf8(raw);
                            CoTaskMemFree(raw);
                            if (callbacks_.on_url_changed) callbacks_.on_url_changed(id_, current_url_);
                        }
                        UpdateNavState();
                        return S_OK;
                    }).Get(), &source_tok_))) {
            source_reg_ = true;
        }

        if (SUCCEEDED(webview_->add_NavigationStarting(
                Microsoft::WRL::Callback<ICoreWebView2NavigationStartingEventHandler>(
                    [this, alive_guard](ICoreWebView2*, ICoreWebView2NavigationStartingEventArgs*) -> HRESULT {
                        if (!alive_guard->load(std::memory_order_acquire)) return S_OK;
                        if (callbacks_.on_loading_changed) callbacks_.on_loading_changed(id_, true);
                        return S_OK;
                    }).Get(), &nav_start_tok_))) {
            nav_start_reg_ = true;
        }

        if (SUCCEEDED(webview_->add_NavigationCompleted(
                Microsoft::WRL::Callback<ICoreWebView2NavigationCompletedEventHandler>(
                    [this, alive_guard](ICoreWebView2*, ICoreWebView2NavigationCompletedEventArgs*) -> HRESULT {
                        if (!alive_guard->load(std::memory_order_acquire)) return S_OK;
                        if (callbacks_.on_loading_changed) callbacks_.on_loading_changed(id_, false);
                        UpdateNavState();
                        return S_OK;
                    }).Get(), &nav_done_tok_))) {
            nav_done_reg_ = true;
        }
    }

    void UpdateNavState() {
        if (!webview_) return;
        BOOL back = FALSE, fwd = FALSE;
        webview_->get_CanGoBack(&back);
        webview_->get_CanGoForward(&fwd);
        can_go_back_ = (back == TRUE);
        can_go_forward_ = (fwd == TRUE);
        if (callbacks_.on_nav_state_changed) {
            callbacks_.on_nav_state_changed(id_, can_go_back_, can_go_forward_);
        }
    }

    std::shared_ptr<std::atomic<bool>> alive_;
    HWND parent_hwnd_ = nullptr;
    HWND host_hwnd_ = nullptr;
    Microsoft::WRL::ComPtr<ICoreWebView2Controller> controller_;
    Microsoft::WRL::ComPtr<ICoreWebView2> webview_;

    EventRegistrationToken title_tok_{}, source_tok_{}, nav_start_tok_{}, nav_done_tok_{};
    bool title_reg_ = false, source_reg_ = false, nav_start_reg_ = false, nav_done_reg_ = false;
    bool desired_visible_ = false;
    bool suspended_ = false;
    bool can_go_back_ = false;
    bool can_go_forward_ = false;
    std::string current_title_;
    std::string current_url_;
    std::string pending_url_;
};
#endif

class DRMWebViewTabStub final : public DRMWebViewTab {
public:
    using DRMWebViewTab::DRMWebViewTab;
    void LoadURL(const std::string& url) override { current_url_ = url; }
    void GoBack() override {}
    void GoForward() override {}
    void Reload() override {}
    void Stop() override {}
    void Resize(uint32_t, uint32_t, int32_t, int32_t) override {}
    void Show() override {}
    void Hide() override {}
    void Suspend() override { suspended_ = true; }
    void Resume() override { suspended_ = false; }
    void Close() override {}
    std::string GetTitle() const override { return "DRM Media"; }
    std::string GetURL() const override { return current_url_; }
    bool CanGoBack() const override { return false; }
    bool CanGoForward() const override { return false; }
    bool IsSuspended() const override { return suspended_; }
private:
    std::string current_url_;
    bool suspended_ = false;
};

std::unique_ptr<DRMWebViewTab> DRMWebViewTab::CreatePlatformTab(
    uint64_t id, const DRMWebViewConfig& config, const DRMWebViewCallbacks& callbacks) {
#if ULB_HAS_WEBVIEW2
    return std::make_unique<DRMWebViewTabWindows>(id, config, callbacks);
#else
    return std::make_unique<DRMWebViewTabStub>(id, config, callbacks);
#endif
}

bool DRMWebViewTab::IsRuntimeAvailable() {
#if ULB_HAS_WEBVIEW2
    LPWSTR ver = nullptr;
    HRESULT hr = GetAvailableCoreWebView2BrowserVersionString(nullptr, &ver);
    if (SUCCEEDED(hr) && ver) {
        CoTaskMemFree(ver);
        return true;
    }
    return false;
#else
    return false;
#endif
}

std::string DRMWebViewTab::RuntimeBackendName() {
#if ULB_HAS_WEBVIEW2
    return "Windows Native WebView2 (Lazy Child-HWND + TrySuspend)";
#else
    return "Fallback Stub";
#endif
}

} // namespace ulb::drm
#endif
