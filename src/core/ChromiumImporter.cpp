#include "core/ChromiumImporter.h"
#include "core/BookmarkStore.h"
#include "core/OmniboxEngine.h"
#include "core/Settings.h"
#include "core/Utils.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <unordered_set>

#if defined(_WIN32)
#include <windows.h>
#include <shlobj.h>
#endif

namespace ulb {

namespace {

std::filesystem::path GetLocalAppData() {
#if defined(_WIN32)
    wchar_t path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) {
        return std::filesystem::path(path);
    }
#elif defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / "Library" / "Application Support";
    }
#else
    if (const char* home = std::getenv("HOME")) {
        return std::filesystem::path(home) / ".config";
    }
#endif
    return {};
}

std::filesystem::path GetRoamingAppData() {
#if defined(_WIN32)
    wchar_t path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, path))) {
        return std::filesystem::path(path);
    }
#endif
    return GetLocalAppData();
}

std::string ReadJsonStringAt(const std::string& src, size_t& pos) {
    if (pos >= src.size() || src[pos] != '"') return {};
    ++pos;
    std::string out;
    while (pos < src.size() && src[pos] != '"') {
        if (src[pos] == '\\' && pos + 1 < src.size()) {
            ++pos;
            char c = src[pos];
            switch (c) {
                case 'n': out.push_back('\n'); break;
                case 'r': out.push_back('\r'); break;
                case 't': out.push_back('\t'); break;
                case '"': out.push_back('"'); break;
                case '\\': out.push_back('\\'); break;
                case '/': out.push_back('/'); break;
                default: out.push_back(c); break;
            }
        } else {
            out.push_back(src[pos]);
        }
        ++pos;
    }
    if (pos < src.size() && src[pos] == '"') ++pos;
    return out;
}

} // namespace

size_t ChromiumImporter::CountExtensionsInProfile(const std::filesystem::path& profile_dir) {
    std::error_code ec;
    auto ext_dir = profile_dir / "Extensions";
    if (!std::filesystem::is_directory(ext_dir, ec)) return 0;
    size_t count = 0;
    for (const auto& entry : std::filesystem::directory_iterator(ext_dir, ec)) {
        if (entry.is_directory()) ++count;
    }
    return count;
}

std::vector<DetectedChromiumBrowser> ChromiumImporter::DetectBrowsers() {
    std::vector<DetectedChromiumBrowser> found;
    auto local = GetLocalAppData();
    auto roaming = GetRoamingAppData();

    struct Candidate {
        const char* id;
        const char* name;
        std::filesystem::path base_dir;
        bool direct_profile; // Opera stores Bookmarks directly in Opera Stable/
    };

    std::vector<Candidate> candidates;
#if defined(_WIN32)
    candidates = {
        {"chrome",   "Google Chrome",   local / "Google" / "Chrome" / "User Data", false},
        {"edge",     "Microsoft Edge",  local / "Microsoft" / "Edge" / "User Data", false},
        {"brave",    "Brave Browser",   local / "BraveSoftware" / "Brave-Browser" / "User Data", false},
        {"opera",    "Opera",           roaming / "Opera Software" / "Opera Stable", true},
        {"opera-gx", "Opera GX",        roaming / "Opera Software" / "Opera GX Stable", true},
        {"vivaldi",  "Vivaldi",         local / "Vivaldi" / "User Data", false},
        {"chromium", "Chromium",        local / "Chromium" / "User Data", false},
        {"arc",      "Arc Browser",     local / "Arc" / "User Data", false}
    };
#elif defined(__APPLE__)
    candidates = {
        {"chrome",   "Google Chrome",   local / "Google" / "Chrome", false},
        {"edge",     "Microsoft Edge",  local / "Microsoft Edge", false},
        {"brave",    "Brave Browser",   local / "BraveSoftware" / "Brave-Browser", false},
        {"opera",    "Opera",           local / "com.operasoftware.Opera", true},
        {"vivaldi",  "Vivaldi",         local / "Vivaldi", false},
        {"arc",      "Arc Browser",     local / "Arc" / "User Data", false},
        {"chromium", "Chromium",        local / "Chromium", false}
    };
#else
    candidates = {
        {"chrome",   "Google Chrome",   local / "google-chrome", false},
        {"edge",     "Microsoft Edge",  local / "microsoft-edge", false},
        {"brave",    "Brave Browser",   local / "BraveSoftware" / "Brave-Browser", false},
        {"opera",    "Opera",           local / "opera", true},
        {"vivaldi",  "Vivaldi",         local / "vivaldi", false},
        {"chromium", "Chromium",        local / "chromium", false}
    };
#endif

    std::error_code ec;
    for (const auto& c : candidates) {
        if (c.base_dir.empty() || !std::filesystem::exists(c.base_dir, ec)) continue;

        auto inspect_profile = [&](const std::filesystem::path& pdir, const std::string& pname, const std::string& suffix_id) {
            bool has_bm = std::filesystem::exists(pdir / "Bookmarks", ec);
            bool has_hi = std::filesystem::exists(pdir / "History", ec);
            bool has_pr = std::filesystem::exists(pdir / "Preferences", ec);
            size_t ext_cnt = CountExtensionsInProfile(pdir);
            if (!has_bm && !has_hi && !has_pr && ext_cnt == 0) return;

            DetectedChromiumBrowser item;
            item.id = suffix_id.empty() ? std::string(c.id) : (std::string(c.id) + ":" + suffix_id);
            item.name = c.name;
            item.profile_name = pname;
            item.profile_dir = pdir;
            item.has_bookmarks = has_bm;
            item.has_history = has_hi;
            item.has_preferences = has_pr;
            item.has_extensions = ext_cnt > 0;
            item.extension_count = ext_cnt;
            found.push_back(std::move(item));
        };

        if (c.direct_profile) {
            inspect_profile(c.base_dir, "Default", "");
        } else {
            inspect_profile(c.base_dir / "Default", "Default", "");
            for (int i = 1; i <= 5; ++i) {
                std::string pn = "Profile " + std::to_string(i);
                auto pdir = c.base_dir / pn;
                if (std::filesystem::is_directory(pdir, ec)) {
                    inspect_profile(pdir, pn, "p" + std::to_string(i));
                }
            }
        }
    }

    return found;
}

std::string ChromiumImporter::DetectBrowsersJson() {
    auto list = DetectBrowsers();
    std::ostringstream o;
    o << "[";
    for (size_t i = 0; i < list.size(); ++i) {
        if (i > 0) o << ",";
        const auto& b = list[i];
        o << "{"
          << "\"id\":\"" << util::EscapeJson(b.id) << "\","
          << "\"name\":\"" << util::EscapeJson(b.name) << "\","
          << "\"profile\":\"" << util::EscapeJson(b.profile_name) << "\","
          << "\"path\":\"" << util::EscapeJson(b.profile_dir.string()) << "\","
          << "\"hasBookmarks\":" << (b.has_bookmarks ? "true" : "false") << ","
          << "\"hasHistory\":" << (b.has_history ? "true" : "false") << ","
          << "\"hasPreferences\":" << (b.has_preferences ? "true" : "false") << ","
          << "\"hasExtensions\":" << (b.has_extensions ? "true" : "false") << ","
          << "\"extensionCount\":" << b.extension_count
          << "}";
    }
    o << "]";
    return o.str();
}

size_t ChromiumImporter::ParseBookmarksJsonContent(const std::string& json, BookmarkStore& out_bookmarks,
                                                   const std::string& folder_prefix) {
    // Lightweight, allocation-minimal Chromium Bookmarks JSON object scanner:
    // Extracts every {"name": "...", ..., "type": "url", ..., "url": "..."} entry reliably.
    size_t imported = 0;
    size_t pos = 0;
    while (pos < json.size()) {
        auto type_pos = json.find("\"type\"", pos);
        if (type_pos == std::string::npos) break;

        // Find enclosing object bounds for this node
        size_t obj_start = json.rfind('{', type_pos);
        size_t obj_end = json.find('}', type_pos);
        if (obj_start == std::string::npos || obj_end == std::string::npos) {
            pos = type_pos + 6;
            continue;
        }

        std::string_view block(json.data() + obj_start, obj_end - obj_start + 1);
        if (block.find("\"url\"") != std::string_view::npos) {
            std::string block_str(block);
            auto extract_field = [&](const std::string& key) -> std::string {
                std::string needle = "\"" + key + "\"";
                auto kpos = block_str.find(needle);
                if (kpos == std::string::npos) return {};
                auto colon = block_str.find(':', kpos + needle.size());
                if (colon == std::string::npos) return {};
                auto q = block_str.find('"', colon + 1);
                if (q == std::string::npos) return {};
                return ReadJsonStringAt(block_str, q);
            };
            std::string type_val = extract_field("type");
            std::string url_val = extract_field("url");
            std::string name_val = extract_field("name");
            if (type_val == "url" && !url_val.empty() &&
                (url_val.rfind("http://", 0) == 0 || url_val.rfind("https://", 0) == 0)) {
                out_bookmarks.Add(url_val, name_val.empty() ? util::ExtractHost(url_val) : name_val, folder_prefix, false);
                ++imported;
            }
        }
        pos = obj_end + 1;
    }
    return imported;
}

size_t ChromiumImporter::ImportHistoryFromFile(const std::filesystem::path& history_file, OmniboxEngine& omnibox) {
    // Copy to a temporary file first so importing succeeds even while Chrome/Edge holds a SQLite lock!
    std::error_code ec;
    auto tmp = std::filesystem::temp_directory_path(ec) / ("ulb_import_hist_" + std::to_string(util::NowEpochMs()) + ".db");
    std::filesystem::copy_file(history_file, tmp, std::filesystem::copy_options::overwrite_existing, ec);
    if (ec) return 0;

    std::ifstream ifs(tmp, std::ios::binary);
    if (!ifs) {
        std::filesystem::remove(tmp, ec);
        return 0;
    }

    // Read up to 8 MB of the SQLite History database and extract clean http(s) URLs cleanly without extra SQLite binary bloat
    constexpr size_t kMaxScanBytes = 8 * 1024 * 1024;
    std::string buf;
    buf.resize(kMaxScanBytes);
    ifs.read(buf.data(), static_cast<std::streamsize>(kMaxScanBytes));
    buf.resize(static_cast<size_t>(ifs.gcount()));
    ifs.close();
    std::filesystem::remove(tmp, ec);

    std::unordered_set<std::string> seen;
    size_t count = 0;
    size_t pos = 0;
    while (pos < buf.size() && count < 400) {
        size_t h = buf.find("https://", pos);
        if (h == std::string::npos) break;
        size_t end = h;
        while (end < buf.size() && end - h < 220) {
            unsigned char c = static_cast<unsigned char>(buf[end]);
            if (c < 0x21 || c > 0x7E || c == '"' || c == '\'' || c == '<' || c == '>' || c == '\\') break;
            ++end;
        }
        std::string url = buf.substr(h, end - h);
        pos = end + 1;
        if (url.size() >= 12 && url.find('.') != std::string::npos && seen.insert(url).second) {
            omnibox.RecordVisit(url, util::ExtractHost(url));
            ++count;
        }
    }
    return count;
}

bool ChromiumImporter::ImportPreferencesFromFile(const std::filesystem::path& prefs_file, SettingsStore& settings) {
    std::ifstream ifs(prefs_file);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string content = ss.str();
    if (content.empty()) return false;

    std::string low = util::ToLower(content);
    if (low.find("duckduckgo.com") != std::string::npos) {
        settings.UpdateKeyValue("default_search_engine", "duckduckgo");
    } else if (low.find("search.brave.com") != std::string::npos) {
        settings.UpdateKeyValue("default_search_engine", "brave");
    } else if (low.find("bing.com/search") != std::string::npos) {
        settings.UpdateKeyValue("default_search_engine", "bing");
    } else {
        settings.UpdateKeyValue("default_search_engine", "google");
    }
    settings.Save();
    return true;
}

ChromiumImportResult ChromiumImporter::ImportFromBrowser(
    const std::string& browser_id,
    const ChromiumImportOptions& options,
    BookmarkStore& bookmarks,
    OmniboxEngine& omnibox,
    SettingsStore& settings) {

    ChromiumImportResult result;
    auto detected = DetectBrowsers();
    if (detected.empty()) {
        result.message = "No installed Chrome or Chromium-based browser profiles were found on this machine.";
        return result;
    }

    std::vector<DetectedChromiumBrowser> targets;
    if (browser_id == "all" || browser_id.empty()) {
        targets = detected;
        result.browser_name = "All Chromium Browsers (" + std::to_string(detected.size()) + " profiles)";
    } else {
        for (const auto& b : detected) {
            if (b.id == browser_id) {
                targets.push_back(b);
                result.browser_name = b.name + " (" + b.profile_name + ")";
                break;
            }
        }
    }

    if (targets.empty()) {
        result.message = "Selected browser profile '" + browser_id + "' not found.";
        return result;
    }

    for (const auto& b : targets) {
        if (options.bookmarks && b.has_bookmarks) {
            std::ifstream ifs(b.profile_dir / "Bookmarks");
            if (ifs) {
                std::ostringstream ss;
                ss << ifs.rdbuf();
                result.bookmarks_imported += ParseBookmarksJsonContent(ss.str(), bookmarks, b.name);
            }
        }
        if (options.history && b.has_history) {
            result.history_imported += ImportHistoryFromFile(b.profile_dir / "History", omnibox);
        }
        if (options.extensions && b.has_extensions) {
            result.extensions_detected += b.extension_count;
        }
        if (options.preferences && b.has_preferences) {
            result.preferences_applied = ImportPreferencesFromFile(b.profile_dir / "Preferences", settings) || result.preferences_applied;
        }
    }

    result.ok = true;
    std::ostringstream msg;
    msg << "Imported from " << result.browser_name << ": "
        << result.bookmarks_imported << " bookmarks, "
        << result.history_imported << " history sites, "
        << result.extensions_detected << " extensions detected.";
    result.message = msg.str();
    return result;
}

std::string ChromiumImporter::ResultToJson(const ChromiumImportResult& r) {
    std::ostringstream o;
    o << "{"
      << "\"ok\":" << (r.ok ? "true" : "false") << ","
      << "\"browser\":\"" << util::EscapeJson(r.browser_name) << "\","
      << "\"bookmarks\":" << r.bookmarks_imported << ","
      << "\"history\":" << r.history_imported << ","
      << "\"extensions\":" << r.extensions_detected << ","
      << "\"preferencesApplied\":" << (r.preferences_applied ? "true" : "false") << ","
      << "\"message\":\"" << util::EscapeJson(r.message) << "\""
      << "}";
    return o.str();
}

} // namespace ulb
