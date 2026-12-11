#pragma once

#include "clintrospect/model/section.hpp"

#include <cstddef>
#include <string>

namespace clintrospect::parser {

using HelpSection = SectionKind;

struct SectionHeading {
    bool is_heading = false;
    std::string title;
    std::string inline_content;
};

// Detects section headings structurally rather than by matching a fixed list
// of framework-specific names. A heading is an unindented short line that
// either carries a colon or is followed by a more-indented block.
class SectionDetector {
public:
    SectionHeading detect(
        const std::string& line,
        std::size_t baseline,
        const std::string* next_nonempty = nullptr
    ) const;
};

} // namespace clintrospect::parser
