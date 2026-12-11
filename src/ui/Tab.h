#pragma once

#include <AppCore/AppCore.h>
#include <Ultralight/Listener.h>

#include <cstdint>
#include <string>

namespace ulb {

class UI;

class Tab : public ultralight::ViewListener,
            public ultralight::LoadListener {
public:
    Tab(UI* ui, uint64_t id, uint32_t width, uint32_t height, int x, int y,
        const std::string& user_agent, bool enable_js, bool hw_accel);
    ~Tab() override;

    uint64_t id() const { return id_; }
    ultralight::RefPtr<ultralight::View> view() { return overlay_ ? overlay_->view() : nullptr; }

    void LoadURL(const std::string& url);
    void Show();
    void Hide();
    void Resize(uint32_t width, uint32_t height);
    void MoveTo(int x, int y);

    void Hibernate();
    void Wake();
    bool IsHibernated() const { return hibernated_; }

    const std::string& title() const { return title_; }
    const std::string& url() const { return url_; }
    const std::string& preview_summary() const { return preview_summary_; }
    const std::string& preview_color() const { return preview_color_; }
    const std::string& preview_image() const { return preview_image_; }
    bool is_loading() const { return is_loading_; }
    uint64_t last_active_ms() const { return last_active_ms_; }

    // ViewListener
    void OnChangeTitle(ultralight::View* caller, const ultralight::String& title) override;
    void OnChangeURL(ultralight::View* caller, const ultralight::String& url) override;
    void OnChangeCursor(ultralight::View* caller, ultralight::Cursor cursor) override;
    ultralight::RefPtr<ultralight::View> OnCreateChildView(
        ultralight::View* caller, const ultralight::String& opener_url,
        const ultralight::String& target_url, bool is_popup,
        const ultralight::IntRect& popup_rect) override;

    // LoadListener
    void OnBeginLoading(ultralight::View* caller, uint64_t frame_id, bool is_main_frame, const ultralight::String& url) override;
    void OnFinishLoading(ultralight::View* caller, uint64_t frame_id, bool is_main_frame, const ultralight::String& url) override;
    void OnFailLoading(ultralight::View* caller, uint64_t frame_id, bool is_main_frame, const ultralight::String& url,
                       const ultralight::String& description, const ultralight::String& error_domain, int error_code) override;
    void OnDOMReady(ultralight::View* caller, uint64_t frame_id, bool is_main_frame, const ultralight::String& url) override;
    void OnUpdateHistory(ultralight::View* caller) override;

private:
    void CaptureLivePreviewMetadata();

    UI* ui_ = nullptr;
    uint64_t id_ = 0;
    ultralight::RefPtr<ultralight::Overlay> overlay_;
    std::string title_ = "New Tab";
    std::string url_ = "file:///pages/homepage.html";
    std::string preview_summary_;
    std::string preview_color_ = "#8b5cf6";
    std::string preview_image_;
    bool is_loading_ = false;
    bool hibernated_ = false;
    uint64_t last_active_ms_ = 0;
};

} // namespace ulb
