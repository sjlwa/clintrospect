#include "clintrospect/discovery/discovery.hpp"

#include "clintrospect/discovery/explorer.hpp"

#include <cstdlib>
#include <string>
#include <string_view>
#include <unistd.h>

namespace clintrospect {

std::optional<std::string> resolve_executable(const std::string& executable) {
    if (executable.empty())
        return std::nullopt;

    if (executable.find('/') != std::string::npos) {
        if (::access(executable.c_str(), X_OK) == 0)
            return executable;

        return std::nullopt;
    }

    const char* path = std::getenv("PATH");

    if (path == nullptr)
        return std::nullopt;

    const std::string_view paths(path);
    std::size_t start = 0;

    while (start <= paths.size()) {
        const auto end = paths.find(':', start);
        const auto length = end == std::string_view::npos
                                ? paths.size() - start
                                : end - start;
        const std::string_view dir = paths.substr(start, length);

        std::string candidate;

        if (dir.empty())
            candidate = "./" + executable;
        else
            candidate = std::string(dir) + "/" + executable;

        if (::access(candidate.c_str(), X_OK) == 0)
            return candidate;

        if (end == std::string_view::npos)
            break;

        start = end + 1;
    }

    return std::nullopt;
}

Discovery::Discovery(
    ProcessRunner& runner,
    const parser::HelpParser& help_parser,
    ExplorationPolicy policy
)
    : runner_(runner),
      help_parser_(help_parser),
      policy_(std::move(policy)) {
}

CLI Discovery::discover(const std::string& executable) const {
    Explorer explorer(runner_, help_parser_, policy_);
    CLI cli = explorer.explore(executable);

    if (auto resolved = resolve_executable(executable))
        cli.executable_path = std::move(*resolved);

    return cli;
}

CLI Discovery::discover_path(
    const std::string& executable,
    const std::vector<std::string>& command_path
) const {
    Explorer explorer(runner_, help_parser_, policy_);
    CLI cli = explorer.explore_path(executable, command_path);

    if (auto resolved = resolve_executable(executable))
        cli.executable_path = std::move(*resolved);

    return cli;
}

} // namespace clintrospect
