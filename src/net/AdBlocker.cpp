#include "net/AdBlocker.h"
#include "core/Utils.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace ulb {

AdBlocker::AdBlocker() {
    // Built-in ultra-fast baseline ad, tracker, and fingerprinter rules
    const char* default_ads[] = {
        "doubleclick.net", "googlesyndication.com", "googleadservices.com", "adservice.google.com",
        "adnxs.com", "adsrvr.org", "taboola.com", "outbrain.com", "pubmatic.com", "rubiconproject.com",
        "criteo.com", "criteo.net", "amazon-adsystem.com", "moatads.com", "popads.net"
    };
    const char* default_trackers[] = {
        "google-analytics.com", "analytics.google.com", "googletagmanager.com", "hotjar.com",
        "mixpanel.com", "segment.io", "segment.com", "scorecardresearch.com", "quantserve.com",
        "fullstory.com", "clarity.ms", "connect.facebook.net", "pixel.facebook.com", "bat.bing.com"
    };
    const char* default_fp[] = {
        "fingerprintjs.com", "fpjs.io", "iovation.com", "threatmetrix.com", "perimeterx.net"
    };

    for (const char* h : default_ads) blocked_hosts_[h] = "ad";
    for (const char* h : default_trackers) blocked_hosts_[h] = "tracker";
    for (const char* h : default_fp) blocked_hosts_[h] = "fingerprinter";

    url_substrings_ = {"/pagead/", "/ads/banner", "ad_status.js", "/track/pixel", "collect?v=2"};
}

bool AdBlocker::LoadBlocklist(const std::string& path, const std::string& category) {
    std::ifstream ifs(path);
    if (!ifs) return false;
    std::lock_guard<std::mutex> lock(mtx_);
    std::string line;
    while (std::getline(ifs, line)) {
        std::string s = util::Trim(line);
        if (s.empty() || s[0] == '#' || s[0] == '!') continue;
        if (s.rfind("0.0.0.0 ", 0) == 0 || s.rfind("127.0.0.1 ", 0) == 0) {
            auto sp = s.find_first_of(" \t");
            if (sp != std::string::npos) s = util::Trim(s.substr(sp + 1));
        }
        if (s.rfind("||", 0) == 0) {
            s = s.substr(2);
            auto caret = s.find('^');
            if (caret != std::string::npos) s = s.substr(0, caret);
        }
        auto comment = s.find('#');
        if (comment != std::string::npos) s = util::Trim(s.substr(0, comment));
        if (s.empty()) continue;

        std::string low = util::ToLower(s);
        if (low.find('/') != std::string::npos || low.find('*') != std::string::npos) {
            low.erase(std::remove(low.begin(), low.end(), '*'), low.end());
            if (low.size() >= 4) url_substrings_.push_back(low);
        } else {
            blocked_hosts_[low] = category;
        }
    }
    return true;
}

int AdBlocker::LoadDirectory(const std::string& dir_path) {
    int count = 0;
    std::error_code ec;
    if (!std::filesystem::exists(dir_path, ec)) return 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir_path, ec)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".txt") continue;
        std::string name = util::ToLower(entry.path().filename().string());
        std::string cat = (name.find("track") != std::string::npos) ? "tracker" : "ad";
        if (LoadBlocklist(entry.path().string(), cat)) ++count;
    }
    return count;
}

void AdBlocker::AddBlockedHost(const std::string& host, const std::string& category) {
    std::lock_guard<std::mutex> lock(mtx_);
    blocked_hosts_[util::ToLower(util::Trim(host))] = category;
}

void AdBlocker::AddUrlSubstring(const std::string& needle) {
    std::lock_guard<std::mutex> lock(mtx_);
    url_substrings_.push_back(util::ToLower(needle));
}

void AdBlocker::Clear() {
    std::lock_guard<std::mutex> lock(mtx_);
    blocked_hosts_.clear();
    url_substrings_.clear();
}

void AdBlocker::ResetStats() {
    std::lock_guard<std::mutex> lock(mtx_);
    blocked_by_domain_.clear();
    recent_events_.clear();
    total_blocked_ = 0;
    ads_blocked_ = 0;
    trackers_blocked_ = 0;
    fingerprinters_blocked_ = 0;
    total_requests_ = 0;
}

bool AdBlocker::MatchHost(const std::string& host, std::string& out_category) const {
    if (host.empty()) return false;
    auto it = blocked_hosts_.find(host);
    if (it != blocked_hosts_.end()) {
        out_category = it->second;
        return true;
    }
    size_t dot = host.find('.');
    while (dot != std::string::npos && dot + 1 < host.size()) {
        std::string suffix = host.substr(dot + 1);
        auto sit = blocked_hosts_.find(suffix);
        if (sit != blocked_hosts_.end()) {
            out_category = sit->second;
            return true;
        }
        dot = host.find('.', dot + 1);
    }
    return false;
}

bool AdBlocker::MatchUrl(const std::string& url) const {
    for (const auto& sub : url_substrings_) {
        if (!sub.empty() && url.find(sub) != std::string::npos) return true;
    }
    return false;
}

bool AdBlocker::OnNetworkRequest(ultralight::View*, ultralight::NetworkRequest& request) {
    total_requests_.fetch_add(1, std::memory_order_relaxed);
    if (!enabled_.load(std::memory_order_relaxed)) return true;

    std::string url = request.url().utf8().data();
    std::string low = util::ToLower(url);
    if (low.rfind("file://", 0) == 0 || low.rfind("data:", 0) == 0 || low.rfind("about:", 0) == 0) {
        return true;
    }

    std::string host = util::ExtractHost(low);
    std::string category;
    bool blocked = false;

    {
        std::lock_guard<std::mutex> lock(mtx_);
        if (MatchHost(host, category)) {
            blocked = true;
        } else if (MatchUrl(low)) {
            blocked = true;
            category = "ad";
        }
        if (blocked) {
            blocked_by_domain_[host]++;
            recent_events_.push_front(BlockedEvent{host, url.substr(0, 140), category, util::NowIso8601()});
            if (recent_events_.size() > 40) recent_events_.pop_back();
        }
    }

    if (blocked) {
        total_blocked_.fetch_add(1, std::memory_order_relaxed);
        if (category == "tracker") trackers_blocked_.fetch_add(1, std::memory_order_relaxed);
        else if (category == "fingerprinter") fingerprinters_blocked_.fetch_add(1, std::memory_order_relaxed);
        else ads_blocked_.fetch_add(1, std::memory_order_relaxed);
        return false; // Block request at zero network cost
    }
    return true;
}

std::string AdBlocker::GetPrivacyDashboardJson() const {
    std::lock_guard<std::mutex> lock(mtx_);
    std::vector<std::pair<std::string, uint64_t>> top(blocked_by_domain_.begin(), blocked_by_domain_.end());
    std::sort(top.begin(), top.end(), [](const auto& a, const auto& b) { return a.second > b.second; });
    if (top.size() > 10) top.resize(10);

    uint64_t total = total_blocked_.load();
    uint64_t kb_saved = total * 42; // Conservative ~42KB saved per blocked ad/tracker script

    std::ostringstream o;
    o << "{"
      << "\"enabled\":" << (enabled_.load() ? "true" : "false") << ","
      << "\"ruleCount\":" << (blocked_hosts_.size() + url_substrings_.size()) << ","
      << "\"totalRequests\":" << total_requests_.load() << ","
      << "\"totalBlocked\":" << total << ","
      << "\"adsBlocked\":" << ads_blocked_.load() << ","
      << "\"trackersBlocked\":" << trackers_blocked_.load() << ","
      << "\"fingerprintersBlocked\":" << fingerprinters_blocked_.load() << ","
      << "\"bandwidthSavedKB\":" << kb_saved << ","
      << "\"topDomains\":[";
    for (size_t i = 0; i < top.size(); ++i) {
        if (i > 0) o << ",";
        o << "{\"domain\":\"" << util::EscapeJson(top[i].first) << "\",\"count\":" << top[i].second << "}";
    }
    o << "],\"recent\":[";
    for (size_t i = 0; i < recent_events_.size(); ++i) {
        if (i > 0) o << ",";
        const auto& e = recent_events_[i];
        o << "{\"host\":\"" << util::EscapeJson(e.host)
          << "\",\"category\":\"" << util::EscapeJson(e.category)
          << "\",\"timestamp\":\"" << util::EscapeJson(e.timestamp) << "\"}";
    }
    o << "]}";
    return o.str();
}

} // namespace ulb
