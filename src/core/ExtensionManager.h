#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ulb {

struct ExtensionManifest {
    std::string id;
    std::string name;
    std::string version;
    std::string author;
    std::string description;
    std::string category;
    std::vector<std::string> permissions;      // storage | activeTab | tabs | webRequest | clipboard | scripting | notifications
    std::vector<std::string> match_patterns;   // "*" or "https://*.github.com/*"
    std::string content_script;                // Sandboxed JS code
    bool installed = false;
    bool enabled = false;
    bool permissions_approved = false;
    bool built_in_marketplace = false;
};

class ExtensionManager {
public:
    explicit ExtensionManager(std::filesystem::path extensions_dir = {});

    void LoadInstalledFromDisk();
    const std::vector<ExtensionManifest>& catalog() const { return extensions_; }

    // Sandboxed install / permission approval workflow
    bool InstallFromMarketplace(const std::string& id, bool approved_permissions);
    bool ApprovePermissions(const std::string& id);
    bool SetEnabled(const std::string& id, bool enabled);
    bool Uninstall(const std::string& id);

    // Returns sandboxed JS payload wrapped in strict capability proxy for the given URL
    std::string BuildInjectedScriptForUrl(std::string_view url) const;
    static bool MatchesPattern(std::string_view pattern, std::string_view url);

    std::string ToJson() const;

private:
    void SeedMarketplaceCatalog();

    std::filesystem::path extensions_dir_;
    std::vector<ExtensionManifest> extensions_;
};

} // namespace ulb
