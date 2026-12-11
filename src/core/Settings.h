#pragma once

#include <filesystem>
#include <string>

namespace ulb {

struct BrowserSettings {
    // Visual & Theme
    std::string theme = "obsidian";            // obsidian | midnight | neon | light | nord
    std::string accent_color = "#8b5cf6";      // Purple default as requested
    bool animations_enabled = true;
    bool reduce_motion = false;
    bool compact_tabs = false;
    bool mobile_layout_forced = false;
    bool split_view_vertical = false;          // Auto true on portrait/narrow screens

    // Search & Navigation
    std::string default_search_engine = "google"; // google | duckduckgo | bing | brave | perplexity
    std::string shortcut_preset = "vscode";       // vscode | chrome | opera | arc
    bool enable_suggestions = true;
    bool enable_tab_previews = true;

    // Privacy, Security & Networking
    bool enable_adblock = true;
    bool block_trackers = true;
    bool block_fingerprinters = true;
    bool do_not_track = true;
    bool block_third_party_cookies = true;
    bool enable_doh = true;
    bool vpn_enabled = false;
    std::string vpn_region = "auto-ch";

    // Engine & Memory
    bool hardware_acceleration = true;
    bool enable_javascript = true;
    bool tab_hibernation_enabled = true;
    int tab_hibernation_minutes = 15;
    bool enable_drm_webview = true;            // Enabled by default with zero-overhead lazy init
    bool restore_session = true;
    bool offline_first_cache = true;
    bool show_perf_hud = true;

    // AI Copilot
    std::string ai_provider = "local";         // local | gemini | openai | ollama
    std::string ai_endpoint = "http://localhost:11434";
    std::string ai_api_key;
    bool ai_auto_group_tabs = true;

    // User Agent
    bool use_custom_user_agent = false;
    std::string custom_user_agent;
};

class SettingsStore {
public:
    explicit SettingsStore(std::filesystem::path file_path = {});

    bool Load();
    bool Save() const;
    void ResetDefaults();

    BrowserSettings& settings() { return settings_; }
    const BrowserSettings& settings() const { return settings_; }

    bool UpdateKeyValue(const std::string& key, const std::string& value);
    std::string ToJson() const;

private:
    std::filesystem::path file_path_;
    BrowserSettings settings_;
};

} // namespace ulb
