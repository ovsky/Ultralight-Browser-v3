#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace ulb {

struct BuildTargetInfo {
    std::string id;            // windows-x64, windows-arm64, linux-x64, linux-arm64, macos-x64, macos-arm64, android-universal
    std::string label;
    std::string os;
    std::string arch;
    std::string artifact_name;
    std::string local_path;
    uint64_t size_bytes = 0;
    std::string status;        // "ready" | "ci-available" | "building"
    std::string download_url;
};

class BuildManager {
public:
    explicit BuildManager(std::filesystem::path project_root = {});

    std::vector<BuildTargetInfo> ScanTargets() const;
    std::string GetBuildMatrixJson() const;

    // Starts a local native build for the current host or packages into dist/
    std::string TriggerBuild(const std::string& target_id);
    bool OpenOrRevealArtifact(const std::string& target_id) const;

private:
    std::filesystem::path ResolveProjectRoot(std::filesystem::path hint) const;
    std::filesystem::path root_;
};

} // namespace ulb
