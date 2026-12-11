#include "core/WorkspaceManager.h"
#include "core/Utils.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace ulb {

WorkspaceManager::WorkspaceManager() {
    workspaces_ = {
        {"ws-focus", "Focus", "#8b5cf6", "⚡", {}},
        {"ws-dev", "Dev & Code", "#06b6d4", "⌘", {}},
        {"ws-media", "Media & DRM", "#ec4899", "▶", {}},
        {"ws-research", "Research", "#10b981", "✦", {}}
    };
}

void WorkspaceManager::SetActiveWorkspace(const std::string& id) {
    for (const auto& ws : workspaces_) {
        if (ws.id == id) {
            active_id_ = id;
            return;
        }
    }
}

std::string WorkspaceManager::CreateWorkspace(const std::string& name, const std::string& color, const std::string& icon) {
    std::string id = "ws-custom-" + std::to_string(next_custom_id_++);
    workspaces_.push_back(Workspace{id, name.empty() ? "Space" : name, color, icon, {}});
    return id;
}

void WorkspaceManager::AssignTabToWorkspace(uint64_t tab_id, const std::string& workspace_id) {
    RemoveTab(tab_id);
    for (auto& ws : workspaces_) {
        if (ws.id == workspace_id) {
            ws.tab_ids.push_back(tab_id);
            return;
        }
    }
    if (!workspaces_.empty()) {
        workspaces_.front().tab_ids.push_back(tab_id);
    }
}

void WorkspaceManager::RemoveTab(uint64_t tab_id) {
    for (auto& ws : workspaces_) {
        ws.tab_ids.erase(std::remove(ws.tab_ids.begin(), ws.tab_ids.end(), tab_id), ws.tab_ids.end());
    }
}

std::string WorkspaceManager::ClassifyUrlWorkspace(std::string_view url, std::string_view title) {
    std::string host = util::ExtractHost(url);
    std::string low_title = util::ToLower(title);

    if (host.find("github.com") != std::string::npos || host.find("gitlab.") != std::string::npos ||
        host.find("stackoverflow.com") != std::string::npos || host.find("developer.mozilla") != std::string::npos ||
        host.find("npmjs.com") != std::string::npos || host.find("crates.io") != std::string::npos ||
        host.find("vercel.com") != std::string::npos || host.find("localhost") != std::string::npos ||
        low_title.find("docs") != std::string::npos || low_title.find("api") != std::string::npos) {
        return "ws-dev";
    }

    if (host.find("youtube.com") != std::string::npos || host.find("netflix.com") != std::string::npos ||
        host.find("spotify.com") != std::string::npos || host.find("twitch.tv") != std::string::npos ||
        host.find("disneyplus.com") != std::string::npos || host.find("primevideo.com") != std::string::npos ||
        host.find("hulu.com") != std::string::npos || host.find("max.com") != std::string::npos) {
        return "ws-media";
    }

    if (host.find("wikipedia.org") != std::string::npos || host.find("arxiv.org") != std::string::npos ||
        host.find("scholar.google") != std::string::npos || host.find("perplexity.ai") != std::string::npos ||
        host.find("medium.com") != std::string::npos || host.find("substack.com") != std::string::npos ||
        host.find("news.ycombinator") != std::string::npos) {
        return "ws-research";
    }

    return "ws-focus";
}

std::string WorkspaceManager::ToJson() const {
    std::ostringstream o;
    o << "{\"active\":\"" << util::EscapeJson(active_id_) << "\",\"workspaces\":[";
    for (size_t i = 0; i < workspaces_.size(); ++i) {
        if (i > 0) o << ",";
        const auto& w = workspaces_[i];
        o << "{\"id\":\"" << util::EscapeJson(w.id)
          << "\",\"name\":\"" << util::EscapeJson(w.name)
          << "\",\"color\":\"" << util::EscapeJson(w.color)
          << "\",\"icon\":\"" << util::EscapeJson(w.icon)
          << "\",\"tabs\":[";
        for (size_t j = 0; j < w.tab_ids.size(); ++j) {
            if (j > 0) o << ",";
            o << w.tab_ids[j];
        }
        o << "]}";
    }
    o << "]}";
    return o.str();
}

bool WorkspaceManager::ExportLocalSyncBundle(const std::filesystem::path& path) const {
    std::ofstream ofs(path, std::ios::trunc);
    if (!ofs) return false;
    ofs << "{\"schema\":\"ultralight-sync-v3\",\"exportedAt\":\"" << util::NowIso8601()
        << "\",\"data\":" << ToJson() << "}\n";
    return ofs.good();
}

} // namespace ulb
