#pragma once

#include "wraio/model/command.hpp"

#include <optional>
#include <string>

namespace wraio::parser {

// Parses a single command entry such as:
//   container   Manage containers
//   ls, list    List containers
class CommandEntryParser {
public:
    std::optional<Command> parse(const std::string& line) const;
};

} // namespace wraio::parser
