#include "core/BookmarkStore.h"
#include "core/BuildManager.h"
#include "core/ChromiumImporter.h"
#include "core/ExtensionManager.h"
#include "core/OmniboxEngine.h"
#include "core/Settings.h"
#include "core/TerminalRunner.h"
#include "core/Utils.h"
#include "core/Version.h"
#include "core/WorkspaceManager.h"
#include "drm/DRMSettings.h"
#include "net/VpnTunnelManager.h"

#include <cmath>
#include <filesystem>
#include <iostream>
#include <string>

namespace {

int g_failures = 0;

void Expect(bool cond, const char* msg) {
    if (!cond) {
        std::cerr << "[FAIL] " << msg << "\n";
        ++g_failures;
    } else {
        std::cout << "[PASS] " << msg << "\n";
    }
}

void TestUtilsAndOmnibox() {
    using namespace ulb;
    Expect(std::string(kAppVersion) == "3.0.2", "Version is 3.0.2");
    Expect(util::ExtractHost("https://www.YouTube.com/watch?v=123") == "youtube.com", "ExtractHost strips scheme and www");
    Expect(util::LooksLikeUrl("ultralig.ht"), "LooksLikeUrl recognizes bare domain");
    Expect(!util::LooksLikeUrl("best native browser 2026"), "LooksLikeUrl rejects natural query");
    Expect(util::NormalizeUrl("!gh ultralight", "google").find("github.com/search") != std::string::npos, "Bang !gh resolves to GitHub search");

    auto math_val = OmniboxEngine::TryEvalMath("= (12 + 8) * 5");
    Expect(math_val.has_value() && std::abs(*math_val - 100.0) < 1e-6, "Omnibox math evaluator computes =(12+8)*5 = 100");

    OmniboxEngine engine;
    engine.RecordVisit("https://github.com/ovsky/Ultralight-WebBrowser", "Ultralight WebBrowser Repo");
    std::vector<OpenTabHint> tabs{{1, "YouTube Music", "https://music.youtube.com", true, ""}};
    auto sugg = engine.Query("youtube", tabs, {}, "google", 5);
    Expect(!sugg.empty() && sugg.front().kind == "tab" && sugg.front().is_drm, "Omnibox prioritizes open DRM tab match");
}

void TestWorkspacesAndSettings() {
    using namespace ulb;
    Expect(WorkspaceManager::ClassifyUrlWorkspace("https://github.com/ovsky/Ultralight-Browser-v3") == "ws-dev", "AI workspace classifies GitHub as Dev");
    Expect(WorkspaceManager::ClassifyUrlWorkspace("https://www.netflix.com/browse") == "ws-media", "AI workspace classifies Netflix as Media");
    Expect(WorkspaceManager::ClassifyUrlWorkspace("https://arxiv.org/abs/2501.00001") == "ws-research", "AI workspace classifies arXiv as Research");

    auto tmp_settings = std::filesystem::temp_directory_path() / "ulb_test_settings.json";
    SettingsStore store(tmp_settings);
    Expect(store.settings().accent_color == "#8b5cf6", "Default accent color is purple (#8b5cf6)");
    Expect(store.settings().default_search_engine == "google", "Default search engine is Google");
    Expect(store.UpdateKeyValue("shortcut_preset", "chrome"), "Settings updates shortcut preset");
    Expect(store.Save(), "Settings saves to disk");

    SettingsStore reloaded(tmp_settings);
    Expect(reloaded.Load() && reloaded.settings().shortcut_preset == "chrome", "Settings reloads persisted shortcut preset");
    std::filesystem::remove(tmp_settings);
}

void TestDrmExtensionsVpnBuild() {
    using namespace ulb;
    drm::DRMSettings drm;
    Expect(drm.IsDRMRequired("https://www.youtube.com/watch?v=dQw4w9WgXcQ"), "DRM routes YouTube to hardware DRM WebView");
    Expect(drm.IsDRMRequired("https://www.netflix.com/title/80057281"), "DRM routes Netflix to hardware DRM WebView");
    Expect(!drm.IsDRMRequired("https://ultralig.ht/"), "DRM keeps standard sites on Pure-GPU Ultralight");

    ExtensionManager exts;
    Expect(exts.InstallFromMarketplace("github-turbo", false), "Extension installs pending permission approval");
    Expect(!exts.SetEnabled("github-turbo", true), "Extension cannot enable before permission approval");
    Expect(exts.ApprovePermissions("github-turbo"), "Approving permissions activates sandboxed extension");
    auto injected = exts.BuildInjectedScriptForUrl("https://github.com/ovsky");
    Expect(injected.find("github-turbo") != std::string::npos, "Sandboxed extension script injects on matching URL");

    VpnTunnelManager vpn;
    Expect(!vpn.IsConnected(), "VPN starts disconnected");
    Expect(vpn.Connect("is-rek") && vpn.IsConnected(), "VPN connects to Iceland node");
    vpn.Disconnect();
    Expect(!vpn.IsConnected(), "VPN disconnects cleanly");

    BuildManager bm;
    auto targets = bm.ScanTargets();
    Expect(targets.size() >= 7, "BuildManager exposes all 7 multiplatform targets (Win/Linux/macOS x64+ARM64 + Android)");

    TerminalRunner term;
    auto res = term.Execute("sysinfo");
    Expect(res.exit_code == 0 && res.output.find("3.0.2") != std::string::npos, "TerminalRunner built-in sysinfo reports v3.0.2");

    // Verify Chrome / Chromium Bookmarks JSON Importer
    auto tmp_bm = std::filesystem::temp_directory_path() / "ulb_test_chrome_bm.tsv";
    BookmarkStore bm_store(tmp_bm);
    const std::string sample_chrome_json = R"({
      "roots": {
        "bookmark_bar": {
          "children": [
            {"id":"1","name":"Google","type":"url","url":"https://www.google.com/"},
            {"id":"2","name":"YouTube 4K","type":"url","url":"https://www.youtube.com/"}
          ]
        }
      }
    })";
    size_t imported = ChromiumImporter::ParseBookmarksJsonContent(sample_chrome_json, bm_store, "Google Chrome");
    Expect(imported == 2 && bm_store.IsBookmarked("https://www.google.com/"), "ChromiumImporter parses Chrome Bookmarks JSON cleanly");
    std::filesystem::remove(tmp_bm);
}

} // namespace

int main() {
    std::cout << "=== Ultralight Browser v" << ulb::kAppVersion << " Core Unit Tests ===\n";
    TestUtilsAndOmnibox();
    TestWorkspacesAndSettings();
    TestDrmExtensionsVpnBuild();
    if (g_failures > 0) {
        std::cerr << "\nFAILED: " << g_failures << " assertion(s) failed.\n";
        return 1;
    }
    std::cout << "\nALL CORE UNIT TESTS PASSED!\n";
    return 0;
}
