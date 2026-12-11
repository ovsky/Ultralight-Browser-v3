#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ulb {

struct Workspace {
    std::string id;
    std::string name;
    std::string color;
    std::string icon;
    std::vector<uint64_t> tab_ids;
};

class WorkspaceManager {
public:
    WorkspaceManager();

    const std::vector<Workspace>& workspaces() const { return workspaces_; }
    const std::string& active_workspace_id() const { return active_id_; }

    void SetActiveWorkspace(const std::string& id);
    std::string CreateWorkspace(const std::string& name, const std::string& color = "#8b5cf6", const std::string& icon = "⚡");
    void AssignTabToWorkspace(uint64_t tab_id, const std::string& workspace_id);
    void RemoveTab(uint64_t tab_id);

    // AI-native heuristic domain/topic classifier for automatic smart tab grouping
    static std::string ClassifyUrlWorkspace(std::string_view url, std::string_view title = "");

    std::string ToJson() const;
    bool ExportLocalSyncBundle(const std::filesystem::path& path) const;

private:
    std::vector<Workspace> workspaces_;
    std::string active_id_ = "ws-focus";
    uint32_t next_custom_id_ = 1;
};

} // namespace ulb
