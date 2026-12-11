#pragma once

#include <chrono>
#include <cstddef>
#include <string>
#include <vector>

namespace wraio {

// Controls how a CLI is explored. Probe arguments are appended to the current
// command path, e.g. {"container", "--help"}.
struct ExplorationPolicy {
    std::size_t max_depth = 5;
    std::size_t max_commands = 500;

    // Zero means no time budget.
    std::chrono::milliseconds time_budget{0};

    std::vector<std::vector<std::string>> help_probes{
        {"--help"},
        {"-h"},
        {"help"},
    };

    bool inspect_version = true;

    std::vector<std::vector<std::string>> version_probes{
        {"--version"},
        {"-V"},
        {"version"},
    };

    // When true, output must contain a recognizable help section before it is
    // accepted as help. This prevents treating arbitrary output as help.
    bool require_recognized_help = true;
};

} // namespace wraio
