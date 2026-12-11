#pragma once

#include "clintrospect/model/command.hpp"

#include <optional>
#include <string>

namespace clintrospect::parser {

// Parses a single command entry such as:
//   container   Manage containers
//   ls, list    List containers
class CommandEntryParser {
public:
    std::optional<Command> parse(const std::string& line) const;
};

} // namespace clintrospect::parser
