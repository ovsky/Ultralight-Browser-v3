#pragma once

#include <Ultralight/Listener.h>
#include <Ultralight/NetworkRequest.h>

#include <atomic>
#include <deque>
#include <mutex>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace ulb {

struct BlockedEvent {
    std::string host;
    std::string url;
    std::string category; // "ad" | "tracker" | "fingerprinter"
    std::string timestamp;
};

class AdBlocker : public ultralight::NetworkListener {
public:
    AdBlocker();
    ~AdBlocker() override = default;

    bool LoadBlocklist(const std::string& path, const std::string& category = "ad");
    int LoadDirectory(const std::string& dir_path);
    void AddBlockedHost(const std::string& host, const std::string& category = "ad");
    void AddUrlSubstring(const std::string& needle);
    void Clear();

    void SetEnabled(bool enabled) { enabled_.store(enabled, std::memory_order_relaxed); }
    bool IsEnabled() const { return enabled_.load(std::memory_order_relaxed); }

    bool OnNetworkRequest(ultralight::View* caller, ultralight::NetworkRequest& request) override;

    // Privacy Dashboard snapshot
    std::string GetPrivacyDashboardJson() const;
    uint64_t TotalBlocked() const { return total_blocked_.load(std::memory_order_relaxed); }
    void ResetStats();

private:
    bool MatchHost(const std::string& host, std::string& out_category) const;
    bool MatchUrl(const std::string& url) const;

    mutable std::mutex mtx_;
    std::unordered_map<std::string, std::string> blocked_hosts_; // host -> category
    std::vector<std::string> url_substrings_;
    std::unordered_map<std::string, uint64_t> blocked_by_domain_;
    std::deque<BlockedEvent> recent_events_;

    std::atomic<bool> enabled_{true};
    std::atomic<uint64_t> total_blocked_{0};
    std::atomic<uint64_t> ads_blocked_{0};
    std::atomic<uint64_t> trackers_blocked_{0};
    std::atomic<uint64_t> fingerprinters_blocked_{0};
    std::atomic<uint64_t> total_requests_{0};
};

} // namespace ulb
