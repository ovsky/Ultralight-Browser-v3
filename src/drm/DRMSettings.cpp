#include "drm/DRMSettings.h"
#include "core/Utils.h"

#include <fstream>
#include <sstream>

namespace ulb::drm {

DRMSettings::DRMSettings(std::filesystem::path storage_path)
    : storage_path_(std::move(storage_path)) {
    ResetToDefaults();
}

void DRMSettings::ResetToDefaults() {
    enabled_ = true;
    site_rules_.clear();
    const char* defaults[] = {
        "youtube.com", "youtu.be", "youtube-nocookie.com", "music.youtube.com",
        "netflix.com", "disneyplus.com", "primevideo.com", "hulu.com",
        "max.com", "hbomax.com", "open.spotify.com", "spotify.com",
        "tv.apple.com", "music.apple.com", "twitch.tv", "crunchyroll.com",
        "paramountplus.com", "peacocktv.com", "skyshowtime.com", "viaplay.com",
        "canalplus.com", "tidal.com", "deezer.com"
    };
    for (const char* host : defaults) {
        site_rules_[host] = SiteRule{true};
    }
}

void DRMSettings::SetSiteRule(const std::string& host, const SiteRule& rule) {
    site_rules_[util::ToLower(util::Trim(host))] = rule;
}

bool DRMSettings::HostMatches(std::string_view host, std::string_view rule) {
    if (host == rule) return true;
    if (host.size() > rule.size() + 1) {
        size_t offset = host.size() - rule.size();
        if (host[offset - 1] == '.' && host.substr(offset) == rule) {
            return true;
        }
    }
    return false;
}

bool DRMSettings::IsDrmSite(std::string_view url) const {
    std::string host = util::ExtractHost(url);
    if (host.empty()) return false;
    for (const auto& [rule_host, rule] : site_rules_) {
        if (rule.force && HostMatches(host, rule_host)) return true;
    }
    return false;
}

bool DRMSettings::IsDRMRequired(std::string_view url) const {
    return enabled_ && IsDrmSite(url);
}

bool DRMSettings::Load() {
    if (storage_path_.empty()) return false;
    std::ifstream ifs(storage_path_);
    if (!ifs) return false;
    std::string line;
    while (std::getline(ifs, line)) {
        auto pos = line.find("\"");
        if (pos == std::string::npos) continue;
        auto end = line.find("\"", pos + 1);
        if (end == std::string::npos) continue;
        std::string key = line.substr(pos + 1, end - pos - 1);
        if (key == "drm_sites" || key == "force") continue;
        if (key.find('.') != std::string::npos) {
            site_rules_[util::ToLower(key)] = SiteRule{true};
        }
    }
    return true;
}

bool DRMSettings::Save() const {
    if (storage_path_.empty()) return false;
    std::ofstream ofs(storage_path_, std::ios::trunc);
    if (!ofs) return false;
    ofs << "{\n  \"drm_sites\": {\n";
    size_t idx = 0;
    for (const auto& [host, rule] : site_rules_) {
        ofs << "    \"" << util::EscapeJson(host) << "\": { \"force\": " << (rule.force ? "true" : "false") << " }"
            << (++idx < site_rules_.size() ? "," : "") << "\n";
    }
    ofs << "  }\n}\n";
    return ofs.good();
}

} // namespace ulb::drm
