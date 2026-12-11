#pragma once

#include "wraio/core/types.hpp"
#include "wraio/model/option.hpp"

#include <optional>
#include <string>
#include <vector>

namespace wraio::parser {

// Parses a single option entry such as:
//   -o, --output FILE    Write output to FILE
//   --mode={fast,slow}   Processing mode
//   --no-color           Disable color
class OptionParser {
public:
    std::optional<Option> parse(
        const std::string& line,
        OptionScope scope,
        std::vector<std::string>& diagnostics
    ) const;
};

} // namespace wraio::parser
