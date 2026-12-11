#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace ulb {

struct HistoryEntry {
    std::string url;
    std::string title;
    uint32_t visit_count = 1;
    uint64_t last_visit_ms = 0;
};

struct OpenTabHint {
    uint64_t id = 0;
    std::string title;
    std::string url;
    bool is_drm = false;
    std::string preview_thumb;
};

struct OmniboxSuggestion {
    std::string kind;          // "tab" | "bookmark" | "history" | "popular" | "calc" | "bang" | "search" | "url"
    std::string title;
    std::string url;
    std::string subtitle;
    double score = 0.0;
    uint64_t tab_id = 0;
    bool is_drm = false;
    std::string preview_thumb;
};

class OmniboxEngine {
public:
    OmniboxEngine();

    void RecordVisit(const std::string& url, const std::string& title);
    void ClearHistory();
    const std::vector<HistoryEntry>& history() const { return history_; }

    std::vector<OmniboxSuggestion> Query(
        std::string_view input,
        const std::vector<OpenTabHint>& open_tabs,
        const std::vector<std::pair<std::string, std::string>>& bookmarks,
        std::string_view default_engine = "google",
        size_t max_results = 8) const;

    static std::string SuggestionsToJson(const std::vector<OmniboxSuggestion>& items);
    static std::optional<double> TryEvalMath(std::string_view expr);
    static double FuzzyScore(std::string_view query_lower, std::string_view candidate_lower);

private:
    struct PopularSite {
        std::string url;
        std::string title;
        std::string category;
    };

    std::vector<HistoryEntry> history_;
    std::vector<PopularSite> popular_;
};

} // namespace ulb
