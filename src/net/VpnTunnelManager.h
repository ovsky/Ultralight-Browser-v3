#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace ulb {

struct VpnNode {
    std::string id;
    std::string country;
    std::string city;
    std::string flag;
    int latency_ms = 0;
    std::string virtual_ip;
};

class VpnTunnelManager {
public:
    VpnTunnelManager();

    bool Connect(const std::string& node_id = "");
    void Disconnect();
    bool Toggle();

    bool IsConnected() const { return connected_; }
    void SetKillSwitch(bool v) { kill_switch_ = v; }
    void SetDnsOverHttps(bool v) { doh_enabled_ = v; }
    void SetWebRtcGuard(bool v) { webrtc_guard_ = v; }
    void SetCustomProxy(const std::string& proxy_url) { custom_proxy_url_ = proxy_url; }

    std::string GetStatusJson() const;

private:
    std::vector<VpnNode> nodes_;
    std::string active_node_id_ = "auto-ch";
    bool connected_ = false;
    bool kill_switch_ = true;
    bool doh_enabled_ = true;
    bool webrtc_guard_ = true;
    std::string protocol_ = "WireGuard + DoH";
    std::string custom_proxy_url_;
    uint64_t connected_since_ms_ = 0;
};

} // namespace ulb
