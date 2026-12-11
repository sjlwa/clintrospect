#pragma once

#include <string>
#include <vector>

namespace wraio::parser {

// Normalizes possibly wrapped usage lines into a single usage string.
class UsageParser {
public:
    std::string parse(const std::vector<std::string>& lines) const;
};

} // namespace wraio::parser
