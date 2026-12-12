#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace ulb {

class BookmarkStore;
class OmniboxEngine;
class SettingsStore;

struct DetectedChromiumBrowser {
    std::string id;             // chrome | edge | brave | opera | opera-gx | vivaldi | arc | chromium
    std::string name;
    std::string profile_name;   // Default | Profile 1 | ...
    std::filesystem::path profile_dir;
    bool has_bookmarks = false;
    bool has_history = false;
    bool has_preferences = false;
    bool has_extensions = false;
    size_t extension_count = 0;
};

struct ChromiumImportOptions {
    bool bookmarks = true;
    bool history = true;
    bool extensions = true;
    bool preferences = true;
};

struct ChromiumImportResult {
    bool ok = false;
    std::string browser_name;
    size_t bookmarks_imported = 0;
    size_t history_imported = 0;
    size_t extensions_detected = 0;
    bool preferences_applied = false;
    std::string message;
};

class ChromiumImporter {
public:
    // Auto-detect all installed Chromium-based browsers on Windows / Linux / macOS
    static std::vector<DetectedChromiumBrowser> DetectBrowsers();
    static std::string DetectBrowsersJson();

    // Parse a Chromium Bookmarks JSON file (standalone, unit-testable)
    static size_t ParseBookmarksJsonContent(const std::string& json, BookmarkStore& out_bookmarks,
                                            const std::string& folder_prefix = "Imported");

    // Import selected data categories from a detected browser profile (or "all")
    static ChromiumImportResult ImportFromBrowser(
        const std::string& browser_id,
        const ChromiumImportOptions& options,
        BookmarkStore& bookmarks,
        OmniboxEngine& omnibox,
        SettingsStore& settings);

    static std::string ResultToJson(const ChromiumImportResult& r);

private:
    static size_t ImportHistoryFromFile(const std::filesystem::path& history_file, OmniboxEngine& omnibox);
    static bool ImportPreferencesFromFile(const std::filesystem::path& prefs_file, SettingsStore& settings);
    static size_t CountExtensionsInProfile(const std::filesystem::path& profile_dir);
};

} // namespace ulb
