#include "wraio/parser/generic_parser.hpp"

#include "wraio/parser/argument_parser.hpp"
#include "wraio/parser/command_entry_parser.hpp"
#include "wraio/parser/description_continuation_parser.hpp"
#include "wraio/parser/option_parser.hpp"
#include "wraio/parser/section_detector.hpp"
#include "wraio/parser/text_utils.hpp"
#include "wraio/parser/usage_parser.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace wraio::parser {
namespace {

struct Line {
    std::string trimmed;
    std::size_t indent = 0;
};

struct Block {
    HelpSection section = HelpSection::Unknown;
    bool global = false;
    std::vector<Line> lines;
};

Line make_line(const std::string& raw) {
    return Line{trim(raw), leading_indent(raw)};
}

std::size_t base_indent(const std::vector<Line>& lines) {
    for (const auto& line : lines) {
        if (!line.trimmed.empty())
            return line.indent;
    }

    return 0;
}

} // namespace

ParseResult GenericParser::parse(
    const std::string& command_name,
    const std::string& output
) const {
    ParseResult result;
    result.command.name = command_name;
    result.command.has_help = !trim(output).empty();
    result.command.discovery.provenance = Provenance::Help;

    const auto raw_lines = split_lines(output);

    std::vector<Block> blocks;
    blocks.push_back({HelpSection::Unknown, false, {}});

    SectionDetector detector;

    for (const auto& raw : raw_lines) {
        const SectionHeading heading = detector.detect(raw);

        if (heading.section != HelpSection::Unknown) {
            Block block;
            block.section = heading.section;
            block.global = heading.global;

            if (!heading.inline_content.empty())
                block.lines.push_back(make_line(heading.inline_content));

            blocks.push_back(std::move(block));
        } else {
            blocks.back().lines.push_back(make_line(raw));
        }
    }

    std::vector<std::string>& diagnostics = result.diagnostics;
    std::string preamble;

    bool usage_found = false;
    bool options_found = false;
    bool commands_found = false;
    bool arguments_found = false;
    bool description_found = false;
    bool examples_found = false;
    bool known_section_seen = false;

    for (const auto& block : blocks) {
        if (block.section != HelpSection::Unknown)
            known_section_seen = true;

        switch (block.section) {
        case HelpSection::Unknown: {
            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                preamble = DescriptionContinuationParser::append(
                    preamble,
                    line.trimmed
                );
            }
            break;
        }

        case HelpSection::Other:
            break;

        case HelpSection::Usage: {
            std::vector<std::string> usage_lines;
            bool first = true;
            bool usage_ended = false;

            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                const bool continuation =
                    !usage_ended &&
                    (first || line.indent > 0 || line.trimmed.front() == '-' ||
                     line.trimmed.front() == '[' ||
                     line.trimmed.front() == '<');

                if (continuation) {
                    usage_lines.push_back(line.trimmed);
                    first = false;
                } else {
                    usage_ended = true;
                    preamble = DescriptionContinuationParser::append(
                        preamble,
                        line.trimmed
                    );
                }
            }

            UsageParser parser;
            const std::string usage = parser.parse(usage_lines);

            if (!usage.empty()) {
                result.command.usage = usage;
                usage_found = true;
            }
            break;
        }

        case HelpSection::Description: {
            std::string description;

            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                description = DescriptionContinuationParser::append(
                    description,
                    line.trimmed
                );
            }

            if (!description.empty()) {
                if (result.command.description.empty())
                    result.command.description = std::move(description);
                else
                    result.command.description =
                        DescriptionContinuationParser::append(
                            result.command.description,
                            description
                        );

                description_found = true;
            }
            break;
        }

        case HelpSection::Commands: {
            const std::size_t base = base_indent(block.lines);
            CommandEntryParser parser;

            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                if (line.trimmed.front() == '-') {
                    diagnostics.push_back(
                        "unexpected option in commands section: " + line.trimmed
                    );
                    continue;
                }

                if (line.indent > base && !result.command.subcommands.empty()) {
                    auto& last = result.command.subcommands.back();
                    last.description = DescriptionContinuationParser::append(
                        last.description,
                        line.trimmed
                    );
                    continue;
                }

                auto child = parser.parse(line.trimmed);

                if (child) {
                    result.command.subcommands.push_back(std::move(*child));
                    commands_found = true;
                } else {
                    diagnostics.push_back(
                        "unparsed command line: " + line.trimmed
                    );
                }
            }
            break;
        }

        case HelpSection::Options: {
            const std::size_t base = base_indent(block.lines);
            const OptionScope scope =
                block.global ? OptionScope::Global : OptionScope::Local;

            OptionParser parser;
            std::vector<Option> parsed;

            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                if (line.trimmed.front() == '-') {
                    auto option = parser.parse(line.trimmed, scope, diagnostics);

                    if (option)
                        parsed.push_back(std::move(*option));
                    else
                        diagnostics.push_back(
                            "unparsed option line: " + line.trimmed
                        );
                } else if (!parsed.empty() && line.indent > base) {
                    parsed.back().description =
                        DescriptionContinuationParser::append(
                            parsed.back().description,
                            line.trimmed
                        );
                } else {
                    diagnostics.push_back(
                        "unparsed option line: " + line.trimmed
                    );
                }
            }

            options_found = options_found || !parsed.empty();

            for (auto& option : parsed) {
                if (option.scope == OptionScope::Global)
                    result.command.global_options.push_back(std::move(option));
                else
                    result.command.options.push_back(std::move(option));
            }
            break;
        }

        case HelpSection::Arguments: {
            const std::size_t base = base_indent(block.lines);
            ArgumentParser parser;
            std::vector<Argument> parsed;

            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                if (line.indent > base && !parsed.empty()) {
                    parsed.back().description =
                        DescriptionContinuationParser::append(
                            parsed.back().description,
                            line.trimmed
                        );
                    continue;
                }

                auto argument =
                    parser.parse(line.trimmed, parsed.size(), diagnostics);

                if (argument) {
                    parsed.push_back(std::move(*argument));
                } else {
                    diagnostics.push_back(
                        "unparsed argument line: " + line.trimmed
                    );
                }
            }

            arguments_found = arguments_found || !parsed.empty();

            for (auto& argument : parsed)
                result.command.arguments.push_back(std::move(argument));

            break;
        }

        case HelpSection::Examples: {
            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                std::string text = line.trimmed;

                if (starts_with(text, "$ "))
                    text = trim(std::string_view(text).substr(2));

                Example example;
                example.command = std::move(text);
                example.source = "help";

                result.command.examples.push_back(std::move(example));
                examples_found = true;
            }
            break;
        }

        case HelpSection::EnvironmentVariables: {
            for (const auto& line : block.lines) {
                if (line.trimmed.empty())
                    continue;

                diagnostics.push_back(
                    "environment variable (not modeled): " + line.trimmed
                );
            }
            break;
        }
        }
    }

    if (result.command.description.empty() && !preamble.empty())
        result.command.description = std::move(preamble);

    if (result.command.arguments.empty() && result.command.usage.has_value()) {
        ArgumentParser parser;
        auto usage_arguments = parser.parse_usage(*result.command.usage);

        if (!usage_arguments.empty()) {
            result.command.arguments = std::move(usage_arguments);
            arguments_found = true;
        }
    }

    result.recognized_help =
        known_section_seen && result.command.has_help &&
        (usage_found || options_found || commands_found || arguments_found ||
         description_found || examples_found);

    double confidence = 0.0;

    if (result.recognized_help) {
        confidence = 1.0;
        confidence -= std::min(0.5, 0.05 * static_cast<double>(diagnostics.size()));

        if (!usage_found)
            confidence -= 0.1;

        confidence = std::clamp(confidence, 0.1, 1.0);
    }

    result.confidence = confidence;
    result.command.discovery.confidence = confidence;
    result.command.discovery.status = result.recognized_help
                                          ? DiscoveryStatus::Discovered
                                          : DiscoveryStatus::Unavailable;
    result.command.discovery.source = std::string("help");
    result.command.discovery.diagnostics = diagnostics;

    return result;
}

} // namespace wraio::parser
