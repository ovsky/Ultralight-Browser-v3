#include "core/ExtensionManager.h"
#include "core/Utils.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace ulb {

ExtensionManager::ExtensionManager(std::filesystem::path extensions_dir)
    : extensions_dir_(extensions_dir.empty() ? (util::GetUserDataDir() / "extensions") : std::move(extensions_dir)) {
    SeedMarketplaceCatalog();
}

void ExtensionManager::SeedMarketplaceCatalog() {
    extensions_ = {
        {
            "dark-reader-pro", "Obsidian Dark Reader", "3.1.0", "Ultralight Labs",
            "GPU-friendly adaptive dark theme engine for light websites with zero layout shift.",
            "Appearance", {"activeTab", "scripting", "storage"}, {"*"},
            "if(document.documentElement&&!document.documentElement.dataset.ulDark){document.documentElement.dataset.ulDark='1';document.documentElement.style.colorScheme='dark';}",
            true, true, true, true
        },
        {
            "json-prism", "JSON Prism Formatter", "2.4.0", "DevTools Guild",
            "Instantly formats raw JSON responses with collapsible trees and copy-path buttons.",
            "Developer", {"activeTab", "clipboard"}, {"*"},
            "/* JSON Prism sandboxed formatter ready */",
            true, true, true, true
        },
        {
            "sponsor-skip", "Stream SponsorSkip", "1.9.2", "OpenMedia",
            "Skips sponsored segments and cleans video players on YouTube and streaming portals.",
            "Media", {"activeTab", "webRequest"}, {"*youtube.com*"},
            "/* SponsorSkip hook active */",
            false, false, false, true
        },
        {
            "github-turbo", "GitHub Turbo Navigator", "4.0.1", "CodePulse",
            "Adds instant file-tree fuzzy search, PR diff stats, and keyboard review shortcuts on GitHub.",
            "Developer", {"activeTab", "scripting", "storage"}, {"*github.com*"},
            "/* GitHub Turbo Navigator ready */",
            false, false, false, true
        },
        {
            "speed-reader", "Focus Speed Reader", "1.5.0", "ZenRead",
            "Transforms cluttered articles into calm distraction-free typography with bionic emphasis.",
            "Productivity", {"activeTab", "scripting"}, {"*"},
            "/* Focus Speed Reader ready */",
            false, false, false, true
        },
        {
            "privacy-cookie-autovap", "Cookie AutoVaporize", "2.1.0", "ZeroTrack",
            "Automatically clears tracking cookies and localStorage beacons when a tab closes.",
            "Privacy", {"tabs", "webRequest", "notifications"}, {"*"},
            "/* Cookie AutoVaporize sandboxed guard */",
            false, false, false, true
        }
    };
}

void ExtensionManager::LoadInstalledFromDisk() {
    std::error_code ec;
    if (!std::filesystem::exists(extensions_dir_, ec)) return;
    for (const auto& entry : std::filesystem::directory_iterator(extensions_dir_, ec)) {
        if (!entry.is_directory()) continue;
        auto script_path = entry.path() / "content.js";
        if (!std::filesystem::exists(script_path, ec)) continue;
        std::ifstream ifs(script_path);
        std::ostringstream ss;
        ss << ifs.rdbuf();
        std::string id = entry.path().filename().string();
        bool found = false;
        for (auto& ext : extensions_) {
            if (ext.id == id) {
                ext.content_script = ss.str();
                ext.installed = true;
                found = true;
                break;
            }
        }
        if (!found) {
            extensions_.push_back(ExtensionManifest{
                id, id, "1.0.0", "Local Developer",
                "Locally sideloaded extension from " + entry.path().string(),
                "Local", {"activeTab", "scripting"}, {"*"},
                ss.str(), true, false, false, false
            });
        }
    }
}

bool ExtensionManager::InstallFromMarketplace(const std::string& id, bool approved_permissions) {
    for (auto& ext : extensions_) {
        if (ext.id == id) {
            ext.installed = true;
            ext.permissions_approved = approved_permissions;
            ext.enabled = approved_permissions;
            return true;
        }
    }
    return false;
}

bool ExtensionManager::ApprovePermissions(const std::string& id) {
    for (auto& ext : extensions_) {
        if (ext.id == id && ext.installed) {
            ext.permissions_approved = true;
            ext.enabled = true;
            return true;
        }
    }
    return false;
}

bool ExtensionManager::SetEnabled(const std::string& id, bool enabled) {
    for (auto& ext : extensions_) {
        if (ext.id == id && ext.installed) {
            if (enabled && !ext.permissions_approved) return false;
            ext.enabled = enabled;
            return true;
        }
    }
    return false;
}

bool ExtensionManager::Uninstall(const std::string& id) {
    for (auto& ext : extensions_) {
        if (ext.id == id) {
            ext.installed = false;
            ext.enabled = false;
            ext.permissions_approved = false;
            return true;
        }
    }
    return false;
}

bool ExtensionManager::MatchesPattern(std::string_view pattern, std::string_view url) {
    if (pattern == "*" || pattern == "<all_urls>") return true;
    // Simple wildcard '*' matching
    size_t p = 0, u = 0, star = std::string_view::npos, match = 0;
    while (u < url.size()) {
        if (p < pattern.size() && (pattern[p] == '?' || std::tolower(static_cast<unsigned char>(pattern[p])) == std::tolower(static_cast<unsigned char>(url[u])))) {
            ++p; ++u;
        } else if (p < pattern.size() && pattern[p] == '*') {
            star = p++;
            match = u;
        } else if (star != std::string_view::npos) {
            p = star + 1;
            u = ++match;
        } else {
            return false;
        }
    }
    while (p < pattern.size() && pattern[p] == '*') ++p;
    return p == pattern.size();
}

std::string ExtensionManager::BuildInjectedScriptForUrl(std::string_view url) const {
    if (url.rfind("file://", 0) == 0) return {};
    std::ostringstream out;
    for (const auto& ext : extensions_) {
        if (!ext.installed || !ext.enabled || !ext.permissions_approved || ext.content_script.empty()) continue;
        bool matched = false;
        for (const auto& pat : ext.match_patterns) {
            if (MatchesPattern(pat, url)) { matched = true; break; }
        }
        if (!matched) continue;
        // Strict sandboxed IIFE exposing only granted capability tokens
        out << "(function(){'use strict';const ultralight={extensionId:'"
            << util::EscapeJsLiteral(ext.id) << "',permissions:[";
        for (size_t i = 0; i < ext.permissions.size(); ++i) {
            if (i > 0) out << ",";
            out << "'" << util::EscapeJsLiteral(ext.permissions[i]) << "'";
        }
        out << "]};try{" << ext.content_script << "}catch(e){console.warn('[ULB Ext:"
            << util::EscapeJsLiteral(ext.id) << "]',e);}})();\n";
    }
    return out.str();
}

std::string ExtensionManager::ToJson() const {
    std::ostringstream o;
    o << "[";
    for (size_t i = 0; i < extensions_.size(); ++i) {
        if (i > 0) o << ",";
        const auto& e = extensions_[i];
        o << "{"
          << "\"id\":\"" << util::EscapeJson(e.id) << "\","
          << "\"name\":\"" << util::EscapeJson(e.name) << "\","
          << "\"version\":\"" << util::EscapeJson(e.version) << "\","
          << "\"author\":\"" << util::EscapeJson(e.author) << "\","
          << "\"description\":\"" << util::EscapeJson(e.description) << "\","
          << "\"category\":\"" << util::EscapeJson(e.category) << "\","
          << "\"installed\":" << (e.installed ? "true" : "false") << ","
          << "\"enabled\":" << (e.enabled ? "true" : "false") << ","
          << "\"permissionsApproved\":" << (e.permissions_approved ? "true" : "false") << ","
          << "\"permissions\":[";
        for (size_t p = 0; p < e.permissions.size(); ++p) {
            if (p > 0) o << ",";
            o << "\"" << util::EscapeJson(e.permissions[p]) << "\"";
        }
        o << "]}";
    }
    o << "]";
    return o.str();
}

} // namespace ulb
