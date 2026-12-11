#include "core/Settings.h"
#include "core/Utils.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>

namespace ulb {

namespace {
std::string ExtractJsonString(const std::string& json, const std::string& key, const std::string& fallback) {
    std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return fallback;
    pos = json.find('"', pos + 1);
    if (pos == std::string::npos) return fallback;
    ++pos;
    std::string out;
    while (pos < json.size() && json[pos] != '"') {
        if (json[pos] == '\\' && pos + 1 < json.size()) {
            ++pos;
            out.push_back(json[pos]);
        } else {
            out.push_back(json[pos]);
        }
        ++pos;
    }
    return out;
}

bool ExtractJsonBool(const std::string& json, const std::string& key, bool fallback) {
    std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    if (json.compare(pos, 4, "true") == 0) return true;
    if (json.compare(pos, 5, "false") == 0) return false;
    return fallback;
}

int ExtractJsonInt(const std::string& json, const std::string& key, int fallback) {
    std::string needle = "\"" + key + "\"";
    auto pos = json.find(needle);
    if (pos == std::string::npos) return fallback;
    pos = json.find(':', pos + needle.size());
    if (pos == std::string::npos) return fallback;
    ++pos;
    while (pos < json.size() && std::isspace(static_cast<unsigned char>(json[pos]))) ++pos;
    try {
        return std::stoi(json.substr(pos));
    } catch (...) {
        return fallback;
    }
}

bool ParseBool(const std::string& v) {
    std::string l = util::ToLower(util::Trim(v));
    return l == "true" || l == "1" || l == "yes" || l == "on";
}
} // namespace

SettingsStore::SettingsStore(std::filesystem::path file_path)
    : file_path_(file_path.empty() ? (util::GetUserDataDir() / "settings.json") : std::move(file_path)) {}

void SettingsStore::ResetDefaults() {
    settings_ = BrowserSettings{};
}

bool SettingsStore::Load() {
    std::ifstream ifs(file_path_);
    if (!ifs) return false;
    std::ostringstream ss;
    ss << ifs.rdbuf();
    std::string j = ss.str();
    if (j.empty()) return false;

    settings_.theme = ExtractJsonString(j, "theme", settings_.theme);
    settings_.accent_color = ExtractJsonString(j, "accent_color", settings_.accent_color);
    settings_.animations_enabled = ExtractJsonBool(j, "animations_enabled", settings_.animations_enabled);
    settings_.reduce_motion = ExtractJsonBool(j, "reduce_motion", settings_.reduce_motion);
    settings_.compact_tabs = ExtractJsonBool(j, "compact_tabs", settings_.compact_tabs);
    settings_.mobile_layout_forced = ExtractJsonBool(j, "mobile_layout_forced", settings_.mobile_layout_forced);
    settings_.split_view_vertical = ExtractJsonBool(j, "split_view_vertical", settings_.split_view_vertical);

    settings_.default_search_engine = ExtractJsonString(j, "default_search_engine", settings_.default_search_engine);
    settings_.shortcut_preset = ExtractJsonString(j, "shortcut_preset", settings_.shortcut_preset);
    settings_.enable_suggestions = ExtractJsonBool(j, "enable_suggestions", settings_.enable_suggestions);
    settings_.enable_tab_previews = ExtractJsonBool(j, "enable_tab_previews", settings_.enable_tab_previews);

    settings_.enable_adblock = ExtractJsonBool(j, "enable_adblock", settings_.enable_adblock);
    settings_.block_trackers = ExtractJsonBool(j, "block_trackers", settings_.block_trackers);
    settings_.block_fingerprinters = ExtractJsonBool(j, "block_fingerprinters", settings_.block_fingerprinters);
    settings_.do_not_track = ExtractJsonBool(j, "do_not_track", settings_.do_not_track);
    settings_.block_third_party_cookies = ExtractJsonBool(j, "block_third_party_cookies", settings_.block_third_party_cookies);
    settings_.enable_doh = ExtractJsonBool(j, "enable_doh", settings_.enable_doh);
    settings_.vpn_enabled = ExtractJsonBool(j, "vpn_enabled", settings_.vpn_enabled);
    settings_.vpn_region = ExtractJsonString(j, "vpn_region", settings_.vpn_region);

    settings_.hardware_acceleration = ExtractJsonBool(j, "hardware_acceleration", settings_.hardware_acceleration);
    settings_.enable_javascript = ExtractJsonBool(j, "enable_javascript", settings_.enable_javascript);
    settings_.tab_hibernation_enabled = ExtractJsonBool(j, "tab_hibernation_enabled", settings_.tab_hibernation_enabled);
    settings_.tab_hibernation_minutes = ExtractJsonInt(j, "tab_hibernation_minutes", settings_.tab_hibernation_minutes);
    settings_.enable_drm_webview = ExtractJsonBool(j, "enable_drm_webview", settings_.enable_drm_webview);
    settings_.restore_session = ExtractJsonBool(j, "restore_session", settings_.restore_session);
    settings_.offline_first_cache = ExtractJsonBool(j, "offline_first_cache", settings_.offline_first_cache);
    settings_.show_perf_hud = ExtractJsonBool(j, "show_perf_hud", settings_.show_perf_hud);

    settings_.ai_provider = ExtractJsonString(j, "ai_provider", settings_.ai_provider);
    settings_.ai_endpoint = ExtractJsonString(j, "ai_endpoint", settings_.ai_endpoint);
    settings_.ai_api_key = ExtractJsonString(j, "ai_api_key", settings_.ai_api_key);
    settings_.ai_auto_group_tabs = ExtractJsonBool(j, "ai_auto_group_tabs", settings_.ai_auto_group_tabs);
    settings_.use_custom_user_agent = ExtractJsonBool(j, "use_custom_user_agent", settings_.use_custom_user_agent);
    settings_.custom_user_agent = ExtractJsonString(j, "custom_user_agent", settings_.custom_user_agent);
    return true;
}

bool SettingsStore::Save() const {
    std::error_code ec;
    if (file_path_.has_parent_path()) {
        std::filesystem::create_directories(file_path_.parent_path(), ec);
    }
    std::ofstream ofs(file_path_, std::ios::trunc);
    if (!ofs) return false;
    ofs << ToJson();
    return ofs.good();
}

bool SettingsStore::UpdateKeyValue(const std::string& key, const std::string& value) {
    if (key == "theme") settings_.theme = value;
    else if (key == "accent_color") settings_.accent_color = value;
    else if (key == "animations_enabled") settings_.animations_enabled = ParseBool(value);
    else if (key == "reduce_motion") settings_.reduce_motion = ParseBool(value);
    else if (key == "compact_tabs") settings_.compact_tabs = ParseBool(value);
    else if (key == "mobile_layout_forced") settings_.mobile_layout_forced = ParseBool(value);
    else if (key == "split_view_vertical") settings_.split_view_vertical = ParseBool(value);
    else if (key == "default_search_engine") settings_.default_search_engine = value;
    else if (key == "shortcut_preset") settings_.shortcut_preset = value;
    else if (key == "enable_suggestions") settings_.enable_suggestions = ParseBool(value);
    else if (key == "enable_tab_previews") settings_.enable_tab_previews = ParseBool(value);
    else if (key == "enable_adblock") settings_.enable_adblock = ParseBool(value);
    else if (key == "block_trackers") settings_.block_trackers = ParseBool(value);
    else if (key == "block_fingerprinters") settings_.block_fingerprinters = ParseBool(value);
    else if (key == "do_not_track") settings_.do_not_track = ParseBool(value);
    else if (key == "block_third_party_cookies") settings_.block_third_party_cookies = ParseBool(value);
    else if (key == "enable_doh") settings_.enable_doh = ParseBool(value);
    else if (key == "vpn_enabled") settings_.vpn_enabled = ParseBool(value);
    else if (key == "vpn_region") settings_.vpn_region = value;
    else if (key == "hardware_acceleration") settings_.hardware_acceleration = ParseBool(value);
    else if (key == "enable_javascript") settings_.enable_javascript = ParseBool(value);
    else if (key == "tab_hibernation_enabled") settings_.tab_hibernation_enabled = ParseBool(value);
    else if (key == "tab_hibernation_minutes") {
        try { settings_.tab_hibernation_minutes = std::clamp(std::stoi(value), 1, 240); } catch (...) { return false; }
    }
    else if (key == "enable_drm_webview") settings_.enable_drm_webview = ParseBool(value);
    else if (key == "restore_session") settings_.restore_session = ParseBool(value);
    else if (key == "offline_first_cache") settings_.offline_first_cache = ParseBool(value);
    else if (key == "show_perf_hud") settings_.show_perf_hud = ParseBool(value);
    else if (key == "ai_provider") settings_.ai_provider = value;
    else if (key == "ai_endpoint") settings_.ai_endpoint = value;
    else if (key == "ai_api_key") settings_.ai_api_key = value;
    else if (key == "ai_auto_group_tabs") settings_.ai_auto_group_tabs = ParseBool(value);
    else if (key == "use_custom_user_agent") settings_.use_custom_user_agent = ParseBool(value);
    else if (key == "custom_user_agent") settings_.custom_user_agent = value;
    else return false;
    return true;
}

std::string SettingsStore::ToJson() const {
    auto b = [](bool v) { return v ? "true" : "false"; };
    std::ostringstream o;
    o << "{\n"
      << "  \"theme\": \"" << util::EscapeJson(settings_.theme) << "\",\n"
      << "  \"accent_color\": \"" << util::EscapeJson(settings_.accent_color) << "\",\n"
      << "  \"animations_enabled\": " << b(settings_.animations_enabled) << ",\n"
      << "  \"reduce_motion\": " << b(settings_.reduce_motion) << ",\n"
      << "  \"compact_tabs\": " << b(settings_.compact_tabs) << ",\n"
      << "  \"mobile_layout_forced\": " << b(settings_.mobile_layout_forced) << ",\n"
      << "  \"split_view_vertical\": " << b(settings_.split_view_vertical) << ",\n"
      << "  \"default_search_engine\": \"" << util::EscapeJson(settings_.default_search_engine) << "\",\n"
      << "  \"shortcut_preset\": \"" << util::EscapeJson(settings_.shortcut_preset) << "\",\n"
      << "  \"enable_suggestions\": " << b(settings_.enable_suggestions) << ",\n"
      << "  \"enable_tab_previews\": " << b(settings_.enable_tab_previews) << ",\n"
      << "  \"enable_adblock\": " << b(settings_.enable_adblock) << ",\n"
      << "  \"block_trackers\": " << b(settings_.block_trackers) << ",\n"
      << "  \"block_fingerprinters\": " << b(settings_.block_fingerprinters) << ",\n"
      << "  \"do_not_track\": " << b(settings_.do_not_track) << ",\n"
      << "  \"block_third_party_cookies\": " << b(settings_.block_third_party_cookies) << ",\n"
      << "  \"enable_doh\": " << b(settings_.enable_doh) << ",\n"
      << "  \"vpn_enabled\": " << b(settings_.vpn_enabled) << ",\n"
      << "  \"vpn_region\": \"" << util::EscapeJson(settings_.vpn_region) << "\",\n"
      << "  \"hardware_acceleration\": " << b(settings_.hardware_acceleration) << ",\n"
      << "  \"enable_javascript\": " << b(settings_.enable_javascript) << ",\n"
      << "  \"tab_hibernation_enabled\": " << b(settings_.tab_hibernation_enabled) << ",\n"
      << "  \"tab_hibernation_minutes\": " << settings_.tab_hibernation_minutes << ",\n"
      << "  \"enable_drm_webview\": " << b(settings_.enable_drm_webview) << ",\n"
      << "  \"restore_session\": " << b(settings_.restore_session) << ",\n"
      << "  \"offline_first_cache\": " << b(settings_.offline_first_cache) << ",\n"
      << "  \"show_perf_hud\": " << b(settings_.show_perf_hud) << ",\n"
      << "  \"ai_provider\": \"" << util::EscapeJson(settings_.ai_provider) << "\",\n"
      << "  \"ai_endpoint\": \"" << util::EscapeJson(settings_.ai_endpoint) << "\",\n"
      << "  \"ai_api_key\": \"" << util::EscapeJson(settings_.ai_api_key) << "\",\n"
      << "  \"ai_auto_group_tabs\": " << b(settings_.ai_auto_group_tabs) << ",\n"
      << "  \"use_custom_user_agent\": " << b(settings_.use_custom_user_agent) << ",\n"
      << "  \"custom_user_agent\": \"" << util::EscapeJson(settings_.custom_user_agent) << "\"\n"
      << "}\n";
    return o.str();
}

} // namespace ulb
