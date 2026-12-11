#include "core/BookmarkStore.h"
#include "core/Utils.h"

#include <algorithm>
#include <fstream>
#include <sstream>

namespace ulb {

BookmarkStore::BookmarkStore(std::filesystem::path file_path)
    : file_path_(file_path.empty() ? (util::GetUserDataDir() / "bookmarks.tsv") : std::move(file_path)) {
    // Seed sensible default speed-dial bookmarks on fresh profile
    items_ = {
        {next_id_++, "https://github.com/ovsky/Ultralight-WebBrowser", "Ultralight Original", "Bookmarks Bar", false, util::NowEpochMs()},
        {next_id_++, "https://ultralig.ht/", "Ultralight Engine", "Bookmarks Bar", false, util::NowEpochMs()},
        {next_id_++, "https://www.youtube.com/", "YouTube [DRM]", "Media", false, util::NowEpochMs()},
        {next_id_++, "https://github.com/", "GitHub", "Dev", false, util::NowEpochMs()}
    };
}

bool BookmarkStore::Load() {
    std::ifstream ifs(file_path_);
    if (!ifs) return false;
    items_.clear();
    next_id_ = 1;
    std::string line;
    while (std::getline(ifs, line)) {
        if (line.empty()) continue;
        std::istringstream ls(line);
        std::string url, title, folder, offline_s;
        if (std::getline(ls, url, '\t') && std::getline(ls, title, '\t')) {
            std::getline(ls, folder, '\t');
            std::getline(ls, offline_s, '\t');
            items_.push_back(BookmarkItem{
                next_id_++, url, title, folder.empty() ? "Bookmarks Bar" : folder,
                offline_s == "1", util::NowEpochMs()
            });
        }
    }
    return true;
}

bool BookmarkStore::Save() const {
    std::error_code ec;
    if (file_path_.has_parent_path()) std::filesystem::create_directories(file_path_.parent_path(), ec);
    std::ofstream ofs(file_path_, std::ios::trunc);
    if (!ofs) return false;
    for (const auto& b : items_) {
        ofs << b.url << '\t' << b.title << '\t' << b.folder << '\t' << (b.offline_saved ? "1" : "0") << '\n';
    }
    return ofs.good();
}

uint64_t BookmarkStore::Add(const std::string& url, const std::string& title, const std::string& folder, bool offline) {
    for (auto& b : items_) {
        if (b.url == url) {
            if (!title.empty()) b.title = title;
            b.folder = folder;
            b.offline_saved = b.offline_saved || offline;
            Save();
            return b.id;
        }
    }
    uint64_t id = next_id_++;
    items_.push_back(BookmarkItem{id, url, title.empty() ? util::ExtractHost(url) : title, folder, offline, util::NowEpochMs()});
    Save();
    return id;
}

bool BookmarkStore::RemoveById(uint64_t id) {
    auto old = items_.size();
    items_.erase(std::remove_if(items_.begin(), items_.end(), [id](const auto& b) { return b.id == id; }), items_.end());
    if (items_.size() != old) {
        Save();
        return true;
    }
    return false;
}

bool BookmarkStore::RemoveByUrl(const std::string& url) {
    auto old = items_.size();
    items_.erase(std::remove_if(items_.begin(), items_.end(), [&](const auto& b) { return b.url == url; }), items_.end());
    if (items_.size() != old) {
        Save();
        return true;
    }
    return false;
}

bool BookmarkStore::IsBookmarked(const std::string& url) const {
    return std::any_of(items_.begin(), items_.end(), [&](const auto& b) { return b.url == url; });
}

std::vector<std::pair<std::string, std::string>> BookmarkStore::AsPairs() const {
    std::vector<std::pair<std::string, std::string>> out;
    out.reserve(items_.size());
    for (const auto& b : items_) out.emplace_back(b.url, b.title);
    return out;
}

std::string BookmarkStore::ToJson() const {
    std::ostringstream o;
    o << "[";
    for (size_t i = 0; i < items_.size(); ++i) {
        if (i > 0) o << ",";
        const auto& b = items_[i];
        o << "{"
          << "\"id\":" << b.id << ","
          << "\"url\":\"" << util::EscapeJson(b.url) << "\","
          << "\"title\":\"" << util::EscapeJson(b.title) << "\","
          << "\"folder\":\"" << util::EscapeJson(b.folder) << "\","
          << "\"offline\":" << (b.offline_saved ? "true" : "false")
          << "}";
    }
    o << "]";
    return o.str();
}

} // namespace ulb
