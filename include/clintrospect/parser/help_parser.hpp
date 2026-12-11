#pragma once

#include "clintrospect/model/command.hpp"

#include <string>
#include <vector>

namespace clintrospect::parser {

struct ParseResult {
    Command command;
    std::vector<std::string> diagnostics;
    double confidence = 0.0;

    // True when the text was recognized as help output (it contained at least
    // one familiar help section).
    bool recognized_help = false;
};

class HelpParser {
public:
    virtual ~HelpParser() = default;

    virtual ParseResult parse(
        const std::string& command_name,
        const std::string& output
    ) const = 0;
};

} // namespace clintrospect::parser
