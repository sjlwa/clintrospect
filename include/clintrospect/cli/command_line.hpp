#pragma once

#include "clintrospect/core/errors.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace clintrospect::cli {

// A focused command invocation, e.g. "az group --help" becomes executable
// "az" with command path {"group"}.
struct InspectTarget {
    std::string executable;
    std::vector<std::string> command_path;
};

// Splits a command string without invoking a shell. Supports whitespace,
// single/double quotes, and backslash escapes.
Result<std::vector<std::string>> split_command_line(std::string_view text);

// Joins inspect positionals, splits them, and removes a trailing help marker.
// Only the executable and a subcommand path are accepted; other options in the
// target command are rejected.
Result<InspectTarget> parse_inspect_target(
    const std::vector<std::string>& positionals
);

} // namespace clintrospect::cli
