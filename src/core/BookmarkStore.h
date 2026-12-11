#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace ulb {

struct BookmarkItem {
    uint64_t id = 0;
    std::string url;
    std::string title;
    std::string folder = "Bookmarks Bar";
    bool offline_saved = false;
    uint64_t created_at = 0;
};

class BookmarkStore {
public:
    explicit BookmarkStore(std::filesystem::path file_path = {});

    bool Load();
    bool Save() const;

    uint64_t Add(const std::string& url, const std::string& title, const std::string& folder = "Bookmarks Bar", bool offline = false);
    bool RemoveById(uint64_t id);
    bool RemoveByUrl(const std::string& url);
    bool IsBookmarked(const std::string& url) const;

    const std::vector<BookmarkItem>& items() const { return items_; }
    std::vector<std::pair<std::string, std::string>> AsPairs() const;
    std::string ToJson() const;

private:
    std::filesystem::path file_path_;
    std::vector<BookmarkItem> items_;
    uint64_t next_id_ = 1;
};

} // namespace ulb
