#pragma once

#include "wraio/parser/help_parser.hpp"

namespace wraio::parser {

// Framework-agnostic help parser. It recognizes common section headings,
// option and argument styles, and preserves unrecognized lines as diagnostics.
class GenericParser final : public HelpParser {
public:
    ParseResult parse(
        const std::string& command_name,
        const std::string& output
    ) const override;
};

} // namespace wraio::parser
