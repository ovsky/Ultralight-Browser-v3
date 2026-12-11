#pragma once

#include <filesystem>
#include <map>
#include <string>
#include <string_view>

namespace ulb::drm {

struct SiteRule {
    bool force = true;
};

class DRMSettings {
public:
    explicit DRMSettings(std::filesystem::path storage_path = {});

    void ResetToDefaults();
    bool Load();
    bool Save() const;

    bool IsEnabled() const { return enabled_; }
    void SetEnabled(bool enabled) { enabled_ = enabled; }

    void SetSiteRule(const std::string& host, const SiteRule& rule);
    const std::map<std::string, SiteRule>& site_rules() const { return site_rules_; }

    bool IsDRMRequired(std::string_view url) const;
    bool IsDrmSite(std::string_view url) const;

private:
    static bool HostMatches(std::string_view host, std::string_view rule);

    std::filesystem::path storage_path_;
    bool enabled_ = true;
    std::map<std::string, SiteRule> site_rules_;
};

} // namespace ulb::drm
