#pragma once

#include "clintrospect/discovery/exploration_context.hpp"
#include "clintrospect/discovery/exploration_policy.hpp"
#include "clintrospect/execution/process_runner.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/parser/help_parser.hpp"

#include <string>
#include <vector>

namespace clintrospect {

// Recursively explores a CLI using an ordered list of read-only help probes.
// Children are explored depth-first; failures never discard already discovered
// siblings.
class Explorer {
public:
    Explorer(
        ProcessRunner& runner,
        const parser::HelpParser& help_parser,
        ExplorationPolicy policy = {}
    );

    CLI explore(const std::string& executable);

    // Explores only a focused command path, e.g. {"group"} for "az group".
    // The focused command becomes the root of the returned CLI.
    CLI explore_path(
        const std::string& executable,
        const std::vector<std::string>& command_path
    );

    // Uses an externally owned context so callers can cancel, inspect counts,
    // and read diagnostics.
    CLI explore(const std::string& executable, ExplorationContext& context);

    CLI explore_path(
        const std::string& executable,
        const std::vector<std::string>& command_path,
        ExplorationContext& context
    );

private:
    void explore_command(
        Command& command,
        const std::string& executable,
        const std::vector<std::string>& path,
        std::size_t depth,
        ExplorationContext& context
    );

    void discover_version(CLI& cli, ExplorationContext& context);

    ProcessRunner& runner_;
    const parser::HelpParser& help_parser_;
    ExplorationPolicy policy_;
};

} // namespace clintrospect
