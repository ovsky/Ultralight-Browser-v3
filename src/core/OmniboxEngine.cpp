#include "core/OmniboxEngine.h"
#include "core/Utils.h"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <sstream>
#include <unordered_set>

namespace ulb {

namespace {

// Minimal, zero-allocation recursive descent math evaluator (+, -, *, /, ^, parentheses)
class MathParser {
public:
    explicit MathParser(std::string_view s) : s_(s) {}
    std::optional<double> Parse() {
        auto v = ParseExpr();
        SkipWs();
        if (!v || pos_ != s_.size()) return std::nullopt;
        if (!std::isfinite(*v)) return std::nullopt;
        return v;
    }
private:
    void SkipWs() {
        while (pos_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[pos_]))) ++pos_;
    }
    std::optional<double> ParseExpr() {
        auto left = ParseTerm();
        if (!left) return std::nullopt;
        while (true) {
            SkipWs();
            if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) {
                char op = s_[pos_++];
                auto right = ParseTerm();
                if (!right) return std::nullopt;
                left = (op == '+') ? (*left + *right) : (*left - *right);
            } else break;
        }
        return left;
    }
    std::optional<double> ParseTerm() {
        auto left = ParsePower();
        if (!left) return std::nullopt;
        while (true) {
            SkipWs();
            if (pos_ < s_.size() && (s_[pos_] == '*' || s_[pos_] == '/')) {
                char op = s_[pos_++];
                auto right = ParsePower();
                if (!right) return std::nullopt;
                if (op == '/' && *right == 0.0) return std::nullopt;
                left = (op == '*') ? (*left * *right) : (*left / *right);
            } else break;
        }
        return left;
    }
    std::optional<double> ParsePower() {
        auto base = ParseUnary();
        if (!base) return std::nullopt;
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == '^') {
            ++pos_;
            auto exp = ParsePower();
            if (!exp) return std::nullopt;
            return std::pow(*base, *exp);
        }
        return base;
    }
    std::optional<double> ParseUnary() {
        SkipWs();
        if (pos_ < s_.size() && s_[pos_] == '-') {
            ++pos_;
            auto v = ParseUnary();
            return v ? std::optional<double>(-*v) : std::nullopt;
        }
        if (pos_ < s_.size() && s_[pos_] == '+') {
            ++pos_;
            return ParseUnary();
        }
        return ParsePrimary();
    }
    std::optional<double> ParsePrimary() {
        SkipWs();
        if (pos_ >= s_.size()) return std::nullopt;
        if (s_[pos_] == '(') {
            ++pos_;
            auto v = ParseExpr();
            SkipWs();
            if (!v || pos_ >= s_.size() || s_[pos_] != ')') return std::nullopt;
            ++pos_;
            return v;
        }
        size_t start = pos_;
        bool seen_dot = false;
        while (pos_ < s_.size() && (std::isdigit(static_cast<unsigned char>(s_[pos_])) || s_[pos_] == '.')) {
            if (s_[pos_] == '.') {
                if (seen_dot) return std::nullopt;
                seen_dot = true;
            }
            ++pos_;
        }
        if (pos_ == start) return std::nullopt;
        try {
            return std::stod(std::string(s_.substr(start, pos_ - start)));
        } catch (...) {
            return std::nullopt;
        }
    }

    std::string_view s_;
    size_t pos_ = 0;
};

} // namespace

OmniboxEngine::OmniboxEngine() {
    popular_ = {
        {"https://www.google.com/", "Google Search", "Search"},
        {"https://github.com/", "GitHub", "Developer"},
        {"https://www.youtube.com/", "YouTube", "Media [DRM]"},
        {"https://www.netflix.com/", "Netflix", "Media [DRM]"},
        {"https://ultralig.ht/", "Ultralight GPU Engine", "Engine"},
        {"https://news.ycombinator.com/", "Hacker News", "Tech"},
        {"https://stackoverflow.com/", "Stack Overflow", "Developer"},
        {"https://developer.mozilla.org/", "MDN Web Docs", "Docs"},
        {"https://en.wikipedia.org/", "Wikipedia", "Reference"},
        {"https://x.com/", "X (Twitter)", "Social"},
        {"https://www.reddit.com/", "Reddit", "Community"},
        {"https://open.spotify.com/", "Spotify Web", "Media [DRM]"},
        {"https://dribbble.com/", "Dribbble", "Design"},
        {"https://www.behance.net/", "Behance", "Design"},
        {"https://duckduckgo.com/", "DuckDuckGo", "Privacy Search"},
        {"https://www.perplexity.ai/", "Perplexity AI", "AI Search"},
        {"https://linear.app/", "Linear", "Productivity"},
        {"https://vercel.com/", "Vercel", "Cloud"}
    };
}

void OmniboxEngine::RecordVisit(const std::string& url, const std::string& title) {
    if (url.empty() || url.rfind("file://", 0) == 0 || url.rfind("about:", 0) == 0) return;
    uint64_t now = util::NowEpochMs();
    for (auto& h : history_) {
        if (h.url == url) {
            h.visit_count++;
            h.last_visit_ms = now;
            if (!title.empty()) h.title = title;
            return;
        }
    }
    history_.push_back(HistoryEntry{url, title.empty() ? util::ExtractHost(url) : title, 1, now});
    if (history_.size() > 1000) {
        std::sort(history_.begin(), history_.end(), [](const auto& a, const auto& b) {
            return a.last_visit_ms > b.last_visit_ms;
        });
        history_.resize(800);
    }
}

void OmniboxEngine::ClearHistory() {
    history_.clear();
}

std::optional<double> OmniboxEngine::TryEvalMath(std::string_view expr) {
    std::string trimmed = util::Trim(expr);
    if (trimmed.empty()) return std::nullopt;
    bool explicit_calc = (trimmed[0] == '=');
    if (explicit_calc) trimmed = util::Trim(trimmed.substr(1));
    if (trimmed.size() < 3 && !explicit_calc) return std::nullopt;

    bool has_op = false;
    bool has_digit = false;
    for (char c : trimmed) {
        if (std::isdigit(static_cast<unsigned char>(c))) has_digit = true;
        if (c == '+' || c == '-' || c == '*' || c == '/' || c == '^') has_op = true;
    }
    if (!has_digit || (!has_op && !explicit_calc)) return std::nullopt;

    MathParser parser(trimmed);
    return parser.Parse();
}

double OmniboxEngine::FuzzyScore(std::string_view q, std::string_view target) {
    if (q.empty() || target.empty()) return 0.0;
    if (target == q) return 120.0;
    if (target.rfind(q, 0) == 0) return 95.0;
    auto sub = target.find(q);
    if (sub != std::string_view::npos) {
        double pos_bonus = std::max(0.0, 25.0 - static_cast<double>(sub) * 0.8);
        return 60.0 + pos_bonus;
    }

    // Subsequence fuzzy match (fzf-style consecutive bonus)
    size_t qi = 0;
    double score = 0.0;
    int consecutive = 0;
    for (size_t ti = 0; ti < target.size() && qi < q.size(); ++ti) {
        if (target[ti] == q[qi]) {
            ++qi;
            ++consecutive;
            score += 4.0 + consecutive * 2.5;
            if (ti == 0 || target[ti - 1] == '.' || target[ti - 1] == '/' || target[ti - 1] == '-' || target[ti - 1] == ' ') {
                score += 6.0;
            }
        } else {
            consecutive = 0;
        }
    }
    if (qi < q.size()) return 0.0;
    return std::min(55.0, score);
}

std::vector<OmniboxSuggestion> OmniboxEngine::Query(
    std::string_view input,
    const std::vector<OpenTabHint>& open_tabs,
    const std::vector<std::pair<std::string, std::string>>& bookmarks,
    std::string_view default_engine,
    size_t max_results) const {

    std::string trimmed = util::Trim(input);
    std::string q = util::ToLower(trimmed);
    std::vector<OmniboxSuggestion> out;
    std::unordered_set<std::string> seen_urls;

    if (q.empty()) {
        // Show most frequent history + top popular sites
        for (const auto& t : open_tabs) {
            if (out.size() >= 3) break;
            out.push_back(OmniboxSuggestion{"tab", t.title, t.url, "Switch to open tab", 90.0, t.id, t.is_drm, t.preview_thumb});
            seen_urls.insert(t.url);
        }
        for (const auto& p : popular_) {
            if (out.size() >= max_results) break;
            if (seen_urls.insert(p.url).second) {
                out.push_back(OmniboxSuggestion{"popular", p.title, p.url, p.category, 50.0, 0, false, ""});
            }
        }
        return out;
    }

    // 1. Instant calculator hint
    if (auto val = TryEvalMath(trimmed)) {
        std::ostringstream fmt;
        if (std::floor(*val) == *val && std::abs(*val) < 1e12) {
            fmt << static_cast<long long>(*val);
        } else {
            fmt << std::setprecision(8) << *val;
        }
        out.push_back(OmniboxSuggestion{
            "calc",
            "= " + fmt.str(),
            util::BuildSearchUrl(trimmed, default_engine),
            "Instant Calculator",
            200.0,
            0, false, ""
        });
    }

    // 2. Bang shortcut preview (!gh, !yt, !ddg, !wiki, !px)
    if (trimmed[0] == '!') {
        std::string resolved = util::NormalizeUrl(trimmed, default_engine);
        out.push_back(OmniboxSuggestion{
            "bang",
            "Quick Bang: " + trimmed,
            resolved,
            "Jump directly with bang shortcut",
            180.0,
            0, false, ""
        });
    }

    // 3. Open tabs (switch-to-tab with live miniature!)
    for (const auto& t : open_tabs) {
        double s1 = FuzzyScore(q, util::ToLower(t.title));
        double s2 = FuzzyScore(q, util::ToLower(util::ExtractHost(t.url)));
        double best = std::max(s1, s2);
        if (best > 18.0) {
            out.push_back(OmniboxSuggestion{
                "tab", t.title, t.url, "Switch to open tab", best + 35.0, t.id, t.is_drm, t.preview_thumb
            });
            seen_urls.insert(t.url);
        }
    }

    // 4. Bookmarks
    for (const auto& [url, title] : bookmarks) {
        if (seen_urls.count(url)) continue;
        double s = std::max(FuzzyScore(q, util::ToLower(title)), FuzzyScore(q, util::ToLower(util::ExtractHost(url))));
        if (s > 18.0) {
            out.push_back(OmniboxSuggestion{"bookmark", title, url, "Bookmark", s + 25.0, 0, false, ""});
            seen_urls.insert(url);
        }
    }

    // 5. History (Frecency = frequency * exponential recency decay)
    uint64_t now = util::NowEpochMs();
    for (const auto& h : history_) {
        if (seen_urls.count(h.url)) continue;
        double s = std::max(FuzzyScore(q, util::ToLower(h.title)), FuzzyScore(q, util::ToLower(h.url)));
        if (s > 18.0) {
            double age_days = (now > h.last_visit_ms) ? static_cast<double>(now - h.last_visit_ms) / 86400000.0 : 0.0;
            double frecency = std::log1p(static_cast<double>(h.visit_count)) * 12.0 * std::exp(-0.08 * age_days);
            out.push_back(OmniboxSuggestion{"history", h.title, h.url, "History", s + frecency, 0, false, ""});
            seen_urls.insert(h.url);
        }
    }

    // 6. Popular curated sites
    for (const auto& p : popular_) {
        if (seen_urls.count(p.url)) continue;
        double s = std::max(FuzzyScore(q, util::ToLower(p.title)), FuzzyScore(q, util::ToLower(util::ExtractHost(p.url))));
        if (s > 20.0) {
            out.push_back(OmniboxSuggestion{"popular", p.title, p.url, p.category, s, 0, p.category.find("DRM") != std::string::npos, ""});
            seen_urls.insert(p.url);
        }
    }

    // 7. Direct URL or Search fallback
    if (util::LooksLikeUrl(trimmed)) {
        std::string norm = util::NormalizeUrl(trimmed, default_engine);
        if (seen_urls.insert(norm).second) {
            out.push_back(OmniboxSuggestion{"url", "Visit " + trimmed, norm, "Direct navigation", 145.0, 0, false, ""});
        }
    } else {
        out.push_back(OmniboxSuggestion{
            "search",
            "Search \"" + trimmed + "\"",
            util::BuildSearchUrl(trimmed, default_engine),
            "Search via " + std::string(default_engine),
            40.0, 0, false, ""
        });
    }

    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.score > b.score;
    });
    if (out.size() > max_results) out.resize(max_results);
    return out;
}

std::string OmniboxEngine::SuggestionsToJson(const std::vector<OmniboxSuggestion>& items) {
    std::ostringstream o;
    o << "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i > 0) o << ",";
        const auto& s = items[i];
        o << "{"
          << "\"kind\":\"" << util::EscapeJson(s.kind) << "\","
          << "\"title\":\"" << util::EscapeJson(s.title) << "\","
          << "\"url\":\"" << util::EscapeJson(s.url) << "\","
          << "\"subtitle\":\"" << util::EscapeJson(s.subtitle) << "\","
          << "\"score\":" << s.score << ","
          << "\"tabId\":" << s.tab_id << ","
          << "\"isDrm\":" << (s.is_drm ? "true" : "false") << ","
          << "\"preview\":\"" << util::EscapeJson(s.preview_thumb) << "\""
          << "}";
    }
    o << "]";
    return o.str();
}

} // namespace ulb
