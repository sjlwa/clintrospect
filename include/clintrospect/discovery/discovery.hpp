#pragma once

#include "clintrospect/discovery/exploration_policy.hpp"
#include "clintrospect/execution/process_runner.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/parser/help_parser.hpp"

#include <optional>
#include <string>
#include <vector>

namespace clintrospect {

// Resolves an executable name via PATH, or validates a path containing '/'.
std::optional<std::string> resolve_executable(const std::string& executable);

// High-level entry point: resolves the executable, then explores it.
class Discovery {
public:
    Discovery(
        ProcessRunner& runner,
        const parser::HelpParser& help_parser,
        ExplorationPolicy policy = {}
    );

    CLI discover(const std::string& executable) const;

    // Explores a focused command path within the executable.
    CLI discover_path(
        const std::string& executable,
        const std::vector<std::string>& command_path
    ) const;

private:
    ProcessRunner& runner_;
    const parser::HelpParser& help_parser_;
    ExplorationPolicy policy_;
};

} // namespace clintrospect
