#include "core/Utils.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <iomanip>
#include <sstream>

#if defined(_WIN32)
#include <windows.h>
#include <psapi.h>
#include <shellapi.h>
#include <shlobj.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <mach/mach.h>
#include <cstdlib>
#else
#include <unistd.h>
#include <fstream>
#include <cstdlib>
#endif

namespace ulb::util {

std::string EscapeJson(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 16);
    for (unsigned char c : input) {
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    std::snprintf(buf, sizeof(buf), "\\u%04x", c);
                    out += buf;
                } else {
                    out.push_back(static_cast<char>(c));
                }
                break;
        }
    }
    return out;
}

std::string EscapeJsLiteral(std::string_view input) {
    std::string out;
    out.reserve(input.size() + 16);
    for (unsigned char c : input) {
        switch (c) {
            case '\\': out += "\\\\"; break;
            case '\'': out += "\\'"; break;
            case '"': out += "\\\""; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            case '<': out += "\\x3C"; break;
            case '>': out += "\\x3E"; break;
            default:
                if (c >= 0x20) out.push_back(static_cast<char>(c));
                break;
        }
    }
    return out;
}

std::string Trim(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) ++start;
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) --end;
    return std::string(s.substr(start, end - start));
}

std::string ToLower(std::string_view s) {
    std::string res(s);
    std::transform(res.begin(), res.end(), res.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return res;
}

std::string ExtractHost(std::string_view url) {
    std::string s = ToLower(Trim(url));
    auto scheme_pos = s.find("://");
    if (scheme_pos != std::string::npos) {
        s = s.substr(scheme_pos + 3);
    }
    auto slash_pos = s.find_first_of("/?#");
    if (slash_pos != std::string::npos) {
        s = s.substr(0, slash_pos);
    }
    auto at_pos = s.rfind('@');
    if (at_pos != std::string::npos) {
        s = s.substr(at_pos + 1);
    }
    auto colon_pos = s.find(':');
    if (colon_pos != std::string::npos) {
        s = s.substr(0, colon_pos);
    }
    while (s.rfind("www.", 0) == 0) {
        s = s.substr(4);
    }
    return s;
}

std::string UrlEncode(std::string_view value) {
    std::ostringstream escaped;
    escaped.fill('0');
    escaped << std::hex;
    for (unsigned char c : value) {
        if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            escaped << static_cast<char>(c);
        } else if (c == ' ') {
            escaped << '+';
        } else {
            escaped << std::uppercase << '%' << std::setw(2) << static_cast<int>(c) << std::nouppercase;
        }
    }
    return escaped.str();
}

std::string BuildSearchUrl(std::string_view query, std::string_view engine) {
    std::string q = UrlEncode(Trim(query));
    std::string eng = ToLower(engine);
    if (eng == "duckduckgo" || eng == "ddg") return "https://duckduckgo.com/?q=" + q;
    if (eng == "bing") return "https://www.bing.com/search?q=" + q;
    if (eng == "brave") return "https://search.brave.com/search?q=" + q;
    if (eng == "perplexity") return "https://www.perplexity.ai/search?q=" + q;
    if (eng == "youtube" || eng == "yt") return "https://www.youtube.com/results?search_query=" + q;
    if (eng == "github" || eng == "gh") return "https://github.com/search?q=" + q;
    if (eng == "wikipedia" || eng == "wiki") return "https://en.wikipedia.org/w/index.php?search=" + q;
    return "https://www.google.com/search?q=" + q;
}

bool LooksLikeUrl(std::string_view text) {
    std::string s = Trim(text);
    if (s.empty() || s.find(' ') != std::string::npos) return false;
    std::string lower = ToLower(s);
    if (lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0 ||
        lower.rfind("file://", 0) == 0 || lower.rfind("ultralight://", 0) == 0 ||
        lower.rfind("about:", 0) == 0 || lower.rfind("data:", 0) == 0) {
        return true;
    }
    if (lower.rfind("localhost", 0) == 0 && (lower.size() == 9 || lower[9] == ':' || lower[9] == '/')) {
        return true;
    }
    auto dot = s.find('.');
    if (dot != std::string::npos && dot > 0 && dot + 1 < s.size()) {
        // Basic domain heuristic: no spaces, valid TLD char after last dot
        auto last_dot = s.rfind('.');
        size_t tld_end = s.find_first_of("/:?#", last_dot);
        std::string tld = s.substr(last_dot + 1, tld_end == std::string::npos ? std::string::npos : tld_end - last_dot - 1);
        if (tld.size() >= 2 && std::all_of(tld.begin(), tld.end(), [](unsigned char c) { return std::isalpha(c); })) {
            return true;
        }
        // IPv4 check
        bool all_ip = std::all_of(s.begin(), s.end(), [](unsigned char c) {
            return std::isdigit(c) || c == '.' || c == ':' || c == '/';
        });
        if (all_ip) return true;
    }
    return false;
}

std::string NormalizeUrl(std::string_view raw, std::string_view default_search_engine) {
    std::string s = Trim(raw);
    if (s.empty()) return "file:///pages/homepage.html";

    // Handle bang shortcuts (!gh query, !yt query, !ddg query, !wiki query)
    if (s.size() > 3 && s[0] == '!') {
        auto sp = s.find(' ');
        if (sp != std::string::npos) {
            std::string bang = ToLower(s.substr(1, sp - 1));
            std::string rest = Trim(s.substr(sp + 1));
            if (!rest.empty()) {
                if (bang == "g" || bang == "google") return BuildSearchUrl(rest, "google");
                if (bang == "ddg" || bang == "duck") return BuildSearchUrl(rest, "duckduckgo");
                if (bang == "gh" || bang == "github") return BuildSearchUrl(rest, "github");
                if (bang == "yt" || bang == "youtube") return BuildSearchUrl(rest, "youtube");
                if (bang == "w" || bang == "wiki") return BuildSearchUrl(rest, "wikipedia");
                if (bang == "b" || bang == "brave") return BuildSearchUrl(rest, "brave");
                if (bang == "p" || bang == "px") return BuildSearchUrl(rest, "perplexity");
            }
        }
    }

    std::string lower = ToLower(s);
    if (lower == "ultralight://home" || lower == "ultralight://newtab" || lower == "about:newtab") {
        return "file:///pages/homepage.html";
    }
    if (lower == "ultralight://settings") return "file:///pages/settings.html";
    if (lower == "ultralight://extensions") return "file:///pages/extensions.html";
    if (lower == "ultralight://privacy") return "file:///pages/privacy.html";
    if (lower == "ultralight://downloads") return "file:///pages/downloads.html";
    if (lower == "ultralight://history") return "file:///pages/history.html";
    if (lower == "ultralight://bookmarks") return "file:///pages/bookmarks.html";
    if (lower == "ultralight://build") return "file:///pages/build.html";

    if (lower.rfind("http://", 0) == 0 || lower.rfind("https://", 0) == 0 ||
        lower.rfind("file://", 0) == 0 || lower.rfind("about:", 0) == 0 ||
        lower.rfind("data:", 0) == 0) {
        return s;
    }

    if (LooksLikeUrl(s)) {
        if (lower.rfind("localhost", 0) == 0 || lower.rfind("127.", 0) == 0) {
            return "http://" + s;
        }
        return "https://" + s;
    }
    return BuildSearchUrl(s, default_search_engine);
}

std::string NowIso8601() {
    auto now = std::chrono::system_clock::now();
    std::time_t tt = std::chrono::system_clock::to_time_t(now);
    std::tm tm_utc{};
#if defined(_WIN32)
    gmtime_s(&tm_utc, &tt);
#else
    gmtime_r(&tt, &tm_utc);
#endif
    char buf[32];
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm_utc);
    return buf;
}

uint64_t NowEpochMs() {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::system_clock::now().time_since_epoch())
            .count());
}

double GetProcessMemoryMB() {
#if defined(_WIN32)
    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS*>(&pmc), sizeof(pmc))) {
        return static_cast<double>(pmc.WorkingSetSize) / (1024.0 * 1024.0);
    }
    return 0.0;
#elif defined(__APPLE__)
    mach_task_basic_info info{};
    mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
    if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, reinterpret_cast<task_info_t>(&info), &count) == KERN_SUCCESS) {
        return static_cast<double>(info.resident_size) / (1024.0 * 1024.0);
    }
    return 0.0;
#else
    std::ifstream statm("/proc/self/statm");
    long pages = 0, resident = 0;
    if (statm >> pages >> resident) {
        long page_size = sysconf(_SC_PAGESIZE);
        return static_cast<double>(resident) * static_cast<double>(page_size) / (1024.0 * 1024.0);
    }
    return 0.0;
#endif
}

std::filesystem::path GetExecutableDir() {
#if defined(_WIN32)
    wchar_t buf[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, buf, MAX_PATH);
    if (len > 0) {
        return std::filesystem::path(buf).parent_path();
    }
    return std::filesystem::current_path();
#elif defined(__APPLE__)
    char buf[1024];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        return std::filesystem::path(buf).parent_path();
    }
    return std::filesystem::current_path();
#else
    char buf[1024];
    ssize_t len = readlink("/proc/self/exe", buf, sizeof(buf) - 1);
    if (len > 0) {
        buf[len] = '\0';
        return std::filesystem::path(buf).parent_path();
    }
    return std::filesystem::current_path();
#endif
}

std::filesystem::path GetUserDataDir() {
    std::filesystem::path dir;
#if defined(_WIN32)
    wchar_t path[MAX_PATH];
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA, nullptr, 0, path))) {
        dir = std::filesystem::path(path) / "UltralightBrowserV3";
    } else {
        dir = GetExecutableDir() / "user_data";
    }
#else
    const char* home = std::getenv("HOME");
    if (home) {
        dir = std::filesystem::path(home) / ".ultralight-browser-v3";
    } else {
        dir = GetExecutableDir() / "user_data";
    }
#endif
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

bool OpenPathInOS(const std::filesystem::path& path) {
#if defined(_WIN32)
    auto res = reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", path.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    return res > 32;
#elif defined(__APPLE__)
    std::string cmd = "open \"" + path.string() + "\" &";
    return std::system(cmd.c_str()) == 0;
#else
    std::string cmd = "xdg-open \"" + path.string() + "\" >/dev/null 2>&1 &";
    return std::system(cmd.c_str()) == 0;
#endif
}

bool RevealPathInOS(const std::filesystem::path& path) {
#if defined(_WIN32)
    std::wstring arg = L"/select,\"" + path.wstring() + L"\"";
    auto res = reinterpret_cast<intptr_t>(ShellExecuteW(nullptr, L"open", L"explorer.exe", arg.c_str(), nullptr, SW_SHOWNORMAL));
    return res > 32;
#else
    return OpenPathInOS(path.parent_path());
#endif
}

} // namespace ulb::util
