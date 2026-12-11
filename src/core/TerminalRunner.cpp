#include "core/TerminalRunner.h"
#include "core/Utils.h"
#include "core/Version.h"

#include <array>
#include <cstdio>
#include <filesystem>
#include <sstream>

namespace ulb {

TerminalRunner::TerminalRunner()
    : cwd_(std::filesystem::current_path().string()) {}

TerminalResult TerminalRunner::Execute(const std::string& command) {
    TerminalResult res;
    res.cwd = cwd_;
    std::string trimmed = util::Trim(command);
    if (trimmed.empty()) return res;

    // Built-in instant zero-overhead commands
    std::string low = util::ToLower(trimmed);
    if (low == "help") {
        res.output =
            "Ultralight Integrated Terminal v" + std::string(kAppVersion) + "\n"
            "  help          Show terminal commands\n"
            "  sysinfo       Show engine & live RAM telemetry\n"
            "  cd <path>     Change working directory\n"
            "  clear         Clear terminal output\n"
            "  <any command> Execute natively in host shell (PowerShell/sh)\n";
        return res;
    }
    if (low == "sysinfo") {
        std::ostringstream s;
        s << "Browser:  " << kAppName << " v" << kAppVersion << " (" << kPlatformLabel << ")\n"
          << "Engine:   " << kEngineName << "\n"
          << "Memory:   " << static_cast<int>(util::GetProcessMemoryMB()) << " MB working set\n"
          << "CWD:      " << cwd_ << "\n";
        res.output = s.str();
        return res;
    }
    if (low.rfind("cd ", 0) == 0) {
        std::string target = util::Trim(trimmed.substr(3));
        std::error_code ec;
        auto next = std::filesystem::path(target).is_absolute()
                        ? std::filesystem::path(target)
                        : (std::filesystem::path(cwd_) / target);
        if (std::filesystem::is_directory(next, ec)) {
            cwd_ = std::filesystem::canonical(next, ec).string();
            res.cwd = cwd_;
            res.output = "Changed directory to " + cwd_ + "\n";
        } else {
            res.exit_code = 1;
            res.output = "Directory not found: " + target + "\n";
        }
        return res;
    }

#if defined(_WIN32)
    std::string full_cmd = "powershell.exe -NoProfile -NonInteractive -Command \"Set-Location -LiteralPath '" + cwd_ + "'; " + trimmed + "\" 2>&1";
    FILE* pipe = _popen(full_cmd.c_str(), "r");
#else
    std::string full_cmd = "cd \"" + cwd_ + "\" && " + trimmed + " 2>&1";
    FILE* pipe = popen(full_cmd.c_str(), "r");
#endif

    if (!pipe) {
        res.exit_code = -1;
        res.output = "Failed to spawn shell process.\n";
        return res;
    }

    std::array<char, 512> buf{};
    constexpr size_t kMaxOutput = 16384;
    while (std::fgets(buf.data(), static_cast<int>(buf.size()), pipe)) {
        res.output += buf.data();
        if (res.output.size() >= kMaxOutput) {
            res.output += "\n... [output truncated at 16 KB]\n";
            break;
        }
    }

#if defined(_WIN32)
    res.exit_code = _pclose(pipe);
#else
    res.exit_code = pclose(pipe);
#endif
    return res;
}

std::string TerminalRunner::ExecuteToJson(const std::string& command) {
    auto r = Execute(command);
    std::ostringstream o;
    o << "{"
      << "\"exitCode\":" << r.exit_code << ","
      << "\"cwd\":\"" << util::EscapeJson(r.cwd) << "\","
      << "\"output\":\"" << util::EscapeJson(r.output) << "\""
      << "}";
    return o.str();
}

} // namespace ulb
