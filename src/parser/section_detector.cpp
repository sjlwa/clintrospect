#include "wraio/parser/section_detector.hpp"

#include "wraio/parser/text_utils.hpp"

#include <array>

namespace wraio::parser {
namespace {

bool matches(std::string_view candidate, std::initializer_list<std::string_view> names) {
    for (const auto name : names) {
        if (candidate == name)
            return true;
    }

    return false;
}

} // namespace

SectionHeading SectionDetector::detect(const std::string& line) const {
    const std::string trimmed = trim(line);

    if (trimmed.empty())
        return {};

    std::string candidate;
    std::string inline_content;

    if (const auto colon = trimmed.find(':'); colon != std::string::npos) {
        candidate = trim(std::string_view(trimmed).substr(0, colon));
        inline_content = trim(std::string_view(trimmed).substr(colon + 1));
    } else {
        candidate = trimmed;
    }

    const std::string lowered = to_lower(candidate);

    SectionHeading heading;
    heading.inline_content = std::move(inline_content);

    if (matches(lowered, {"usage", "synopsis", "usage: synopsis"})) {
        heading.section = HelpSection::Usage;
    } else if (matches(lowered, {"description", "about this command"})) {
        heading.section = HelpSection::Description;
    } else if (
        matches(
            lowered,
            {
                "commands",
                "available commands",
                "subcommands",
                "command",
                "commands and subcommands",
                "management commands",
                "management command",
                "core commands",
                "common commands",
                "main commands",
                "primary commands",
                "groups",
                "group",
                "command groups",
            }
        )
    ) {
        heading.section = HelpSection::Commands;
    } else if (
        matches(
            lowered,
            {
                "options",
                "flags",
                "global options",
                "global flags",
                "optional arguments",
                "optional flags",
                "additional options",
                "common options",
                "command options",
                "command flags",
            }
        )
    ) {
        heading.section = HelpSection::Options;
        heading.global =
            lowered.find("global") != std::string::npos;
    } else if (
        matches(
            lowered,
            {
                "arguments",
                "argument",
                "positional arguments",
                "positional argument",
                "positional",
                "args",
                "parameters",
            }
        )
    ) {
        heading.section = HelpSection::Arguments;
    } else if (matches(lowered, {"examples", "example"})) {
        heading.section = HelpSection::Examples;
    } else if (
        matches(
            lowered,
            {
                "environment variables",
                "environment variable",
                "environment",
                "env variables",
                "env",
            }
        )
    ) {
        heading.section = HelpSection::EnvironmentVariables;
    } else if (
        matches(
            lowered,
            {
                "learn more",
                "see also",
                "related commands",
                "notes",
                "note",
                "authors",
                "reporting bugs",
                "copyright",
                "license",
                "aliases",
                "files",
            }
        )
    ) {
        heading.section = HelpSection::Other;
    }

    return heading;
}

} // namespace wraio::parser
