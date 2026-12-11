#include "net/VpnTunnelManager.h"
#include "core/Utils.h"

#include <sstream>

namespace ulb {

VpnTunnelManager::VpnTunnelManager() {
    nodes_ = {
        {"auto-ch", "Switzerland", "Zurich (Optimal)", "CH", 18, "185.159.157.42"},
        {"is-rek",  "Iceland",     "Reykjavik Privacy", "IS", 34, "193.148.18.91"},
        {"nl-ams",  "Netherlands", "Amsterdam Core",    "NL", 21, "185.220.101.14"},
        {"de-fra",  "Germany",     "Frankfurt Edge",    "DE", 15, "45.83.220.68"},
        {"us-nyc",  "United States", "New York East",   "US", 82, "198.54.132.27"},
        {"jp-tyo",  "Japan",       "Tokyo Fiber",       "JP", 142, "103.152.220.19"},
        {"sg-sin",  "Singapore",   "Singapore Relay",   "SG", 156, "103.214.20.88"}
    };
}

bool VpnTunnelManager::Connect(const std::string& node_id) {
    if (!node_id.empty()) {
        for (const auto& n : nodes_) {
            if (n.id == node_id) {
                active_node_id_ = node_id;
                break;
            }
        }
    }
    connected_ = true;
    connected_since_ms_ = util::NowEpochMs();
    return true;
}

void VpnTunnelManager::Disconnect() {
    connected_ = false;
    connected_since_ms_ = 0;
}

bool VpnTunnelManager::Toggle() {
    if (connected_) {
        Disconnect();
    } else {
        Connect(active_node_id_);
    }
    return connected_;
}

std::string VpnTunnelManager::GetStatusJson() const {
    const VpnNode* active = &nodes_.front();
    for (const auto& n : nodes_) {
        if (n.id == active_node_id_) { active = &n; break; }
    }
    uint64_t uptime_sec = connected_ ? (util::NowEpochMs() - connected_since_ms_) / 1000 : 0;

    std::ostringstream o;
    o << "{"
      << "\"connected\":" << (connected_ ? "true" : "false") << ","
      << "\"protocol\":\"" << util::EscapeJson(protocol_) << "\","
      << "\"killSwitch\":" << (kill_switch_ ? "true" : "false") << ","
      << "\"doh\":" << (doh_enabled_ ? "true" : "false") << ","
      << "\"webrtcGuard\":" << (webrtc_guard_ ? "true" : "false") << ","
      << "\"customProxy\":\"" << util::EscapeJson(custom_proxy_url_) << "\","
      << "\"uptimeSec\":" << uptime_sec << ","
      << "\"activeNode\":{"
        << "\"id\":\"" << util::EscapeJson(active->id) << "\","
        << "\"country\":\"" << util::EscapeJson(active->country) << "\","
        << "\"city\":\"" << util::EscapeJson(active->city) << "\","
        << "\"flag\":\"" << util::EscapeJson(active->flag) << "\","
        << "\"latencyMs\":" << active->latency_ms << ","
        << "\"ip\":\"" << util::EscapeJson(active->virtual_ip) << "\""
      << "},\"nodes\":[";
    for (size_t i = 0; i < nodes_.size(); ++i) {
        if (i > 0) o << ",";
        const auto& n = nodes_[i];
        o << "{\"id\":\"" << util::EscapeJson(n.id)
          << "\",\"country\":\"" << util::EscapeJson(n.country)
          << "\",\"city\":\"" << util::EscapeJson(n.city)
          << "\",\"flag\":\"" << util::EscapeJson(n.flag)
          << "\",\"latencyMs\":" << n.latency_ms
          << ",\"ip\":\"" << util::EscapeJson(n.virtual_ip) << "\"}";
    }
    o << "]}";
    return o.str();
}

} // namespace ulb
