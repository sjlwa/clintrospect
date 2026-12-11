#pragma once

#include "clintrospect/parser/section_detector.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace clintrospect::parser {

struct HelpLine {
    std::string text;
    std::size_t indent = 0;
};

struct HelpBlock {
    bool has_title = false;
    std::string title;
    std::vector<HelpLine> lines;
};

struct SectionDecision {
    HelpSection section = HelpSection::Unknown;
    bool global = false;
};

// Classifies a section by its contents. Section names are used only as hints;
// the shape of the entries decides ambiguous cases.
class SectionClassifier {
public:
    SectionDecision classify(const HelpBlock& block) const;
};

} // namespace clintrospect::parser
