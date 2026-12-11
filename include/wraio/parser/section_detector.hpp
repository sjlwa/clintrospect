#pragma once

#include <string>

namespace wraio::parser {

enum class HelpSection {
    Unknown,
    Usage,
    Description,
    Commands,
    Options,
    Arguments,
    Examples,
    EnvironmentVariables,
    Other
};

struct SectionHeading {
    HelpSection section = HelpSection::Unknown;

    // True when the heading refers to global options/flags.
    bool global = false;

    // Content that followed an inline heading, e.g. "Usage: prog [OPTIONS]".
    std::string inline_content;
};

// Recognizes common help section headings. Headings may stand alone or be
// followed by inline content after a colon.
class SectionDetector {
public:
    SectionHeading detect(const std::string& line) const;
};

} // namespace wraio::parser
