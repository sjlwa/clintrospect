#pragma once

#include "clintrospect/model/argument.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace clintrospect::parser {

// Parses positional arguments from an "Arguments" section and from usage
// syntax such as "prog [OPTIONS] <FILE> [EXTRA...]".
class ArgumentParser {
public:
    std::optional<Argument> parse(
        const std::string& line,
        std::size_t index,
        std::vector<std::string>& diagnostics
    ) const;

    std::vector<Argument> parse_usage(const std::string& usage) const;
};

} // namespace clintrospect::parser
