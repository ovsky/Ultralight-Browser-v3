#pragma once

#include <string>

namespace ulb {

struct TerminalResult {
    int exit_code = 0;
    std::string output;
    std::string cwd;
};

class TerminalRunner {
public:
    TerminalRunner();

    TerminalResult Execute(const std::string& command);
    std::string ExecuteToJson(const std::string& command);
    const std::string& cwd() const { return cwd_; }

private:
    std::string cwd_;
};

} // namespace ulb
