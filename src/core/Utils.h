#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace ulb::util {

std::string EscapeJson(std::string_view input);
std::string EscapeJsLiteral(std::string_view input);
std::string Trim(std::string_view s);
std::string ToLower(std::string_view s);
std::string ExtractHost(std::string_view url);
std::string NormalizeUrl(std::string_view raw, std::string_view default_search_engine = "google");
bool LooksLikeUrl(std::string_view text);
std::string BuildSearchUrl(std::string_view query, std::string_view engine = "google");
std::string UrlEncode(std::string_view value);
std::string NowIso8601();
uint64_t NowEpochMs();
double GetProcessMemoryMB();
std::filesystem::path GetExecutableDir();
std::filesystem::path GetUserDataDir();
bool OpenPathInOS(const std::filesystem::path& path);
bool RevealPathInOS(const std::filesystem::path& path);

} // namespace ulb::util
