#include "ui/Tab.h"
#include "ui/UI.h"
#include "core/DownloadManager.h"
#include "core/ExtensionManager.h"
#include "core/Utils.h"
#include "net/AdBlocker.h"

namespace ulb {

Tab::Tab(UI* ui, uint64_t id, uint32_t width, uint32_t height, int x, int y,
         const std::string& user_agent, bool enable_js, bool hw_accel)
    : ui_(ui), id_(id), last_active_ms_(util::NowEpochMs()) {
    ultralight::ViewConfig cfg;
    cfg.initial_device_scale = ui_->window()->scale();
    cfg.enable_javascript = enable_js;
    cfg.is_accelerated = hw_accel;
    cfg.is_transparent = false;

    if (!user_agent.empty()) {
        cfg.user_agent = ultralight::String(user_agent.c_str());
    } else {
        cfg.user_agent = ultralight::String(
            "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
            "(KHTML, like Gecko) Chrome/134.0.0.0 Safari/537.36 UltralightBrowser/3.0.2");
    }

    auto renderer = ultralight::App::instance()->renderer();
    auto v = renderer->CreateView(width > 0 ? width : 800, height > 0 ? height : 600, cfg, nullptr);
    overlay_ = ultralight::Overlay::Create(ui_->window(), v, x, y);

    v->set_view_listener(this);
    v->set_load_listener(this);
    if (ui_->download_manager()) v->set_download_listener(ui_->download_manager());
    if (ui_->adblocker()) v->set_network_listener(ui_->adblocker());
}

Tab::~Tab() {
    if (auto v = view()) {
        v->set_view_listener(nullptr);
        v->set_load_listener(nullptr);
        v->set_download_listener(nullptr);
        v->set_network_listener(nullptr);
    }
}

void Tab::LoadURL(const std::string& url) {
    url_ = url;
    hibernated_ = false;
    last_active_ms_ = util::NowEpochMs();
    if (auto v = view()) {
        v->LoadURL(ultralight::String(url.c_str()));
    }
}

void Tab::Show() {
    last_active_ms_ = util::NowEpochMs();
    if (hibernated_) Wake();
    if (overlay_) {
        overlay_->Show();
        overlay_->Focus();
    }
}

void Tab::Hide() {
    if (overlay_) {
        overlay_->Hide();
        overlay_->Unfocus();
    }
}

void Tab::Resize(uint32_t width, uint32_t height) {
    if (overlay_) {
        overlay_->Resize(width > 1 ? width : 1, height > 1 ? height : 1);
    }
}

void Tab::MoveTo(int x, int y) {
    if (overlay_) overlay_->MoveTo(x, y);
}

void Tab::Hibernate() {
    if (hibernated_ || url_.rfind("file://", 0) == 0) return;
    hibernated_ = true;
    if (auto v = view()) {
        v->LoadHTML("<html><body style='background:#0b0a12;color:#8b5cf6;font-family:sans-serif;display:flex;align-items:center;justify-content:center;height:100vh'>Tab Hibernated to Save RAM</body></html>");
    }
}

void Tab::Wake() {
    if (!hibernated_) return;
    hibernated_ = false;
    if (auto v = view() && !url_.empty()) {
        view()->LoadURL(ultralight::String(url_.c_str()));
    }
}

void Tab::OnChangeTitle(ultralight::View*, const ultralight::String& title) {
    std::string t = title.utf8().data();
    if (!t.empty()) title_ = t;
    ui_->NotifyTabChanged(id_);
}

void Tab::OnChangeURL(ultralight::View*, const ultralight::String& url) {
    std::string u = url.utf8().data();
    if (!u.empty() && u != "about:blank") url_ = u;
    ui_->OnTabUrlUpdated(id_, url_, title_);
}

void Tab::OnChangeCursor(ultralight::View*, ultralight::Cursor cursor) {
    if (ui_ && ui_->window()) ui_->window()->SetCursor(cursor);
}

ultralight::RefPtr<ultralight::View> Tab::OnCreateChildView(
    ultralight::View*, const ultralight::String&, const ultralight::String& target_url,
    bool, const ultralight::IntRect&) {
    std::string target = target_url.utf8().data();
    if (!target.empty()) {
        ui_->CreateTab(target, true);
    }
    return nullptr;
}

void Tab::OnBeginLoading(ultralight::View*, uint64_t, bool is_main_frame, const ultralight::String& url) {
    if (!is_main_frame) return;
    is_loading_ = true;
    std::string u = url.utf8().data();
    if (!u.empty() && u != "about:blank") url_ = u;
    ui_->NotifyTabChanged(id_);
}

void Tab::OnFinishLoading(ultralight::View*, uint64_t, bool is_main_frame, const ultralight::String&) {
    if (!is_main_frame) return;
    is_loading_ = false;
    CaptureLivePreviewMetadata();
    ui_->NotifyTabChanged(id_);
}

void Tab::OnFailLoading(ultralight::View*, uint64_t, bool is_main_frame, const ultralight::String& url,
                        const ultralight::String& description, const ultralight::String&, int) {
    if (!is_main_frame) return;
    is_loading_ = false;
    preview_summary_ = std::string("Failed to load: ") + description.utf8().data();
    ui_->NotifyTabChanged(id_);
}

void Tab::OnDOMReady(ultralight::View* caller, uint64_t, bool is_main_frame, const ultralight::String& url) {
    if (!is_main_frame || !caller) return;
    std::string u = url.utf8().data();

    // Inject lightweight passive smooth-wheel momentum controller (fixes Ultralight coarse wheel jump)
    const char* smooth_scroll_js =
        "(function(){if(window.__ulbSmoothScroll)return;window.__ulbSmoothScroll=1;"
        "var target=null,velY=0,raf=0;"
        "function findScrollable(el){while(el&&el!==document.body&&el!==document.documentElement){"
        "var st=getComputedStyle(el);if((st.overflowY==='auto'||st.overflowY==='scroll')&&el.scrollHeight>el.clientHeight+2)return el;"
        "el=el.parentElement;}return document.scrollingElement||document.documentElement;}"
        "function step(){if(!target||Math.abs(velY)<0.4){velY=0;raf=0;return;}"
        "var d=velY*0.24;target.scrollTop+=d;velY-=d;raf=requestAnimationFrame(step);}"
        "window.addEventListener('wheel',function(e){"
        "if(e.defaultPrevented||e.ctrlKey||e.metaKey||Math.abs(e.deltaX)>Math.abs(e.deltaY))return;"
        "var sc=findScrollable(e.target);if(!sc||sc.scrollHeight<=sc.clientHeight+1)return;"
        "var dy=e.deltaY;if(e.deltaMode===1)dy*=36;else if(e.deltaMode===2)dy*=window.innerHeight*0.85;"
        "dy=Math.max(-220,Math.min(220,dy));"
        "if((dy<0&&sc.scrollTop<=0)||(dy>0&&sc.scrollTop+sc.clientHeight>=sc.scrollHeight-1))return;"
        "e.preventDefault();target=sc;velY+=dy*0.92;if(!raf)raf=requestAnimationFrame(step);"
        "},{passive:false});})();";
    caller->EvaluateScript(smooth_scroll_js);

    // Bind lightweight page-side bridge for our custom Ultralight Homepage!
    if (u.find("homepage.html") != std::string::npos) {
        ui_->BindHomepageBridge(caller);
    } else if (ui_->extension_manager()) {
        std::string payload = ui_->extension_manager()->BuildInjectedScriptForUrl(u);
        if (!payload.empty()) {
            caller->EvaluateScript(ultralight::String(payload.c_str()));
        }
    }
    CaptureLivePreviewMetadata();
    ui_->NotifyTabChanged(id_);
}

void Tab::OnUpdateHistory(ultralight::View*) {
    ui_->NotifyTabChanged(id_);
}

void Tab::CaptureLivePreviewMetadata() {
    auto v = view();
    if (!v || hibernated_) return;
    // Fast zero-copy JS metadata extraction for real-time tab hover miniature cards
    const char* script =
        "(function(){try{"
        "var d=document.querySelector('meta[name=\"description\"]');"
        "var og=document.querySelector('meta[property=\"og:image\"]');"
        "var tc=document.querySelector('meta[name=\"theme-color\"]');"
        "var txt=d&&d.content?d.content:(document.body?document.body.innerText.replace(/\\s+/g,' ').slice(0,140):'');"
        "return JSON.stringify({s:txt,i:og?og.content:'',c:tc?tc.content:''});"
        "}catch(e){return '{}';}})();";
    ultralight::String exc;
    ultralight::String res = v->EvaluateScript(script, &exc);
    std::string raw = res.utf8().data();
    auto extract = [&](const std::string& key) -> std::string {
        std::string needle = "\"" + key + "\":\"";
        auto p = raw.find(needle);
        if (p == std::string::npos) return {};
        p += needle.size();
        std::string out;
        while (p < raw.size() && raw[p] != '"') {
            if (raw[p] == '\\' && p + 1 < raw.size()) { ++p; out.push_back(raw[p]); }
            else out.push_back(raw[p]);
            ++p;
        }
        return out;
    };
    std::string s = extract("s");
    std::string img = extract("i");
    std::string col = extract("c");
    if (!s.empty()) preview_summary_ = s;
    if (!img.empty()) preview_image_ = img;
    if (!col.empty() && col[0] == '#') preview_color_ = col;
}

} // namespace ulb
