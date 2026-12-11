#include "clintrospect/parser/generic_parser.hpp"

#include "clintrospect/parser/argument_parser.hpp"
#include "clintrospect/parser/command_entry_parser.hpp"
#include "clintrospect/parser/description_continuation_parser.hpp"
#include "clintrospect/parser/option_parser.hpp"
#include "clintrospect/parser/section_classifier.hpp"
#include "clintrospect/parser/section_detector.hpp"
#include "clintrospect/parser/text_utils.hpp"
#include "clintrospect/parser/usage_parser.hpp"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace clintrospect::parser {
namespace {

HelpLine make_line(const std::string& raw) {
    return HelpLine{trim(raw), leading_indent(raw)};
}

std::size_t base_indent(const std::vector<HelpLine>& lines) {
    for (const auto& line : lines) {
        if (!line.text.empty())
            return line.indent;
    }

    return 0;
}

std::size_t compute_baseline(const std::vector<std::string>& raw_lines) {
    std::size_t baseline = static_cast<std::size_t>(-1);

    for (const auto& raw : raw_lines) {
        if (trim(raw).empty())
            continue;

        baseline = std::min(baseline, leading_indent(raw));
    }

    if (baseline == static_cast<std::size_t>(-1))
        return 0;

    return baseline;
}

const std::string* next_nonempty(
    const std::vector<std::string>& raw_lines,
    std::size_t index
) {
    for (std::size_t i = index + 1; i < raw_lines.size(); ++i) {
        if (!trim(raw_lines[i]).empty())
            return &raw_lines[i];
    }

    return nullptr;
}

void append_description(std::string& destination, const std::string& text) {
    if (text.empty())
        return;

    destination = DescriptionContinuationParser::append(destination, text);
}

void append_subcommand(
    std::vector<Command>& subcommands,
    Command child
) {
    const auto existing = std::find_if(
        subcommands.begin(),
        subcommands.end(),
        [&](const Command& command) { return command.name == child.name; }
    );

    if (existing == subcommands.end()) {
        subcommands.push_back(std::move(child));
        return;
    }

    if (existing->description.empty() && !child.description.empty())
        existing->description = std::move(child.description);
}

SectionEntry make_text_entry(const HelpLine& line) {
    SectionEntry entry;
    entry.kind = SectionEntryKind::Text;

    if (!line.text.empty())
        entry.lines.push_back(line.text);

    return entry;
}

SectionEntry make_labeled_entry(
    SectionEntryKind kind,
    std::string label,
    std::string description,
    const HelpLine& line,
    bool global = false
) {
    SectionEntry entry;
    entry.kind = kind;
    entry.label = std::move(label);
    entry.description = std::move(description);
    entry.global = global;

    if (!line.text.empty())
        entry.lines.push_back(line.text);

    return entry;
}

void append_entry_line(SectionEntry& entry, const HelpLine& line) {
    if (!line.text.empty())
        entry.lines.push_back(line.text);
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
    const std::size_t baseline = compute_baseline(raw_lines);

    std::vector<HelpBlock> blocks;
    HelpBlock current;

    SectionDetector detector;

    for (std::size_t i = 0; i < raw_lines.size(); ++i) {
        const auto& raw = raw_lines[i];
        const auto heading =
            detector.detect(raw, baseline, next_nonempty(raw_lines, i));

        if (!heading.is_heading) {
            current.lines.push_back(make_line(raw));
            continue;
        }

        if (current.has_title || !current.lines.empty())
            blocks.push_back(std::move(current));

        current = HelpBlock{};
        current.has_title = true;
        current.title = heading.title;

        if (!heading.inline_content.empty())
            current.lines.push_back(make_line(heading.inline_content));
    }

    if (current.has_title || !current.lines.empty())
        blocks.push_back(std::move(current));

    std::vector<std::string>& diagnostics = result.diagnostics;
    std::string preamble;

    bool usage_found = false;
    bool options_found = false;
    bool commands_found = false;
    bool arguments_found = false;
    bool description_found = false;
    bool examples_found = false;
    bool known_section_seen = false;

    SectionClassifier classifier;

    for (const auto& block : blocks) {
        if (!block.has_title) {
            CommandSection section;
            section.kind = SectionKind::Description;

            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                append_description(preamble, line.text);
                section.entries.push_back(make_text_entry(line));
            }

            if (!section.entries.empty())
                result.command.sections.push_back(std::move(section));

            continue;
        }

        const SectionDecision decision = classifier.classify(block);

        if (decision.section != HelpSection::Unknown &&
            decision.section != HelpSection::Other) {
            known_section_seen = true;
        }

        CommandSection section;
        section.title = block.title;
        section.kind = decision.section;
        result.command.sections.push_back(std::move(section));
        CommandSection& current_section = result.command.sections.back();

        switch (decision.section) {
        case HelpSection::Unknown:
        case HelpSection::Other: {
            diagnostics.push_back("unmodeled section: " + block.title);

            for (const auto& line : block.lines) {
                if (!line.text.empty())
                    current_section.entries.push_back(make_text_entry(line));
            }
            break;
        }

        case HelpSection::Usage: {
            std::vector<std::string> usage_lines;
            std::vector<HelpLine> trailing_lines;
            bool first = true;
            bool usage_ended = false;

            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                const bool continuation =
                    !usage_ended &&
                    (first || line.indent > 0 || line.text.front() == '-' ||
                     line.text.front() == '[' || line.text.front() == '<');

                if (continuation) {
                    usage_lines.push_back(line.text);
                    current_section.entries.push_back(make_text_entry(line));
                    first = false;
                } else {
                    usage_ended = true;
                    append_description(preamble, line.text);
                    trailing_lines.push_back(line);
                }
            }

            if (!trailing_lines.empty()) {
                CommandSection description_section;
                description_section.kind = SectionKind::Description;

                for (const auto& line : trailing_lines)
                    description_section.entries.push_back(
                        make_text_entry(line)
                    );

                result.command.sections.push_back(
                    std::move(description_section)
                );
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
                if (line.text.empty())
                    continue;

                append_description(description, line.text);
                current_section.entries.push_back(make_text_entry(line));
            }

            if (!description.empty()) {
                append_description(result.command.description, description);
                description_found = true;
            }
            break;
        }

        case HelpSection::Context: {
            const std::size_t base = base_indent(block.lines);
            std::string description;
            std::size_t last_entry = static_cast<std::size_t>(-1);

            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                if (line.indent != base) {
                    if (last_entry != static_cast<std::size_t>(-1)) {
                        SectionEntry& entry =
                            current_section.entries[last_entry];

                        append_description(entry.description, line.text);
                        append_entry_line(entry, line);
                    }

                    continue;
                }

                const auto [signature, text] =
                    split_signature_description(line.text);

                current_section.entries.push_back(make_labeled_entry(
                    SectionEntryKind::Text,
                    signature,
                    text,
                    line
                ));
                last_entry = current_section.entries.size() - 1;

                if (signature.empty() || text.empty())
                    continue;

                append_description(description, text);
            }

            if (!description.empty()) {
                append_description(result.command.description, description);
                description_found = true;
            }
            break;
        }

        case HelpSection::Commands: {
            const std::size_t base = base_indent(block.lines);
            CommandEntryParser parser;

            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                if (line.text.front() == '-') {
                    diagnostics.push_back(
                        "unexpected option in commands section: " + line.text
                    );
                    current_section.entries.push_back(make_text_entry(line));
                    continue;
                }

                if (line.indent > base && !result.command.subcommands.empty()) {
                    auto& last = result.command.subcommands.back();
                    append_description(last.description, line.text);

                    if (!current_section.entries.empty() &&
                        current_section.entries.back().kind ==
                            SectionEntryKind::Command) {
                        SectionEntry& entry = current_section.entries.back();
                        append_description(entry.description, line.text);
                        append_entry_line(entry, line);
                    } else {
                        current_section.entries.push_back(
                            make_text_entry(line)
                        );
                    }

                    continue;
                }

                auto child = parser.parse(line.text);

                if (child) {
                    current_section.entries.push_back(make_labeled_entry(
                        SectionEntryKind::Command,
                        child->name,
                        child->description,
                        line
                    ));
                    append_subcommand(
                        result.command.subcommands,
                        std::move(*child)
                    );
                    commands_found = true;
                } else {
                    diagnostics.push_back(
                        "unparsed command line: " + line.text
                    );
                    current_section.entries.push_back(make_text_entry(line));
                }
            }
            break;
        }

        case HelpSection::Options: {
            const std::size_t base = base_indent(block.lines);
            const OptionScope scope =
                decision.global ? OptionScope::Global : OptionScope::Local;

            OptionParser parser;
            std::vector<Option> parsed;
            std::size_t last_entry = static_cast<std::size_t>(-1);

            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                if (line.text.front() == '-') {
                    const std::string signature =
                        split_signature_description(line.text).first;

                    auto option = parser.parse(line.text, scope, diagnostics);

                    if (option) {
                        current_section.entries.push_back(make_labeled_entry(
                            SectionEntryKind::Option,
                            signature,
                            option->description,
                            line,
                            option->scope == OptionScope::Global
                        ));
                        last_entry = current_section.entries.size() - 1;
                        parsed.push_back(std::move(*option));
                    } else {
                        diagnostics.push_back(
                            "unparsed option line: " + line.text
                        );
                        current_section.entries.push_back(
                            make_text_entry(line)
                        );
                        last_entry = static_cast<std::size_t>(-1);
                    }
                } else if (!parsed.empty() && line.indent > base) {
                    append_description(parsed.back().description, line.text);

                    if (last_entry != static_cast<std::size_t>(-1)) {
                        SectionEntry& entry =
                            current_section.entries[last_entry];

                        append_description(entry.description, line.text);
                        append_entry_line(entry, line);
                    }
                } else {
                    diagnostics.push_back(
                        "unparsed option line: " + line.text
                    );
                    current_section.entries.push_back(make_text_entry(line));
                    last_entry = static_cast<std::size_t>(-1);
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
            std::size_t last_entry = static_cast<std::size_t>(-1);

            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                if (line.indent > base && !parsed.empty()) {
                    append_description(parsed.back().description, line.text);

                    if (last_entry != static_cast<std::size_t>(-1)) {
                        SectionEntry& entry =
                            current_section.entries[last_entry];

                        append_description(entry.description, line.text);
                        append_entry_line(entry, line);
                    }

                    continue;
                }

                const std::string signature =
                    split_signature_description(line.text).first;

                auto argument =
                    parser.parse(line.text, parsed.size(), diagnostics);

                if (argument) {
                    current_section.entries.push_back(make_labeled_entry(
                        SectionEntryKind::Argument,
                        signature,
                        argument->description,
                        line
                    ));
                    last_entry = current_section.entries.size() - 1;
                    parsed.push_back(std::move(*argument));
                } else {
                    diagnostics.push_back(
                        "unparsed argument line: " + line.text
                    );
                    current_section.entries.push_back(make_text_entry(line));
                    last_entry = static_cast<std::size_t>(-1);
                }
            }

            arguments_found = arguments_found || !parsed.empty();

            for (auto& argument : parsed)
                result.command.arguments.push_back(std::move(argument));

            break;
        }

        case HelpSection::Examples: {
            for (const auto& line : block.lines) {
                if (line.text.empty())
                    continue;

                std::string text = line.text;

                if (starts_with(text, "$ "))
                    text = trim(std::string_view(text).substr(2));

                current_section.entries.push_back(make_labeled_entry(
                    SectionEntryKind::Example,
                    text,
                    {},
                    line
                ));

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
                if (line.text.empty())
                    continue;

                const auto [signature, text] =
                    split_signature_description(line.text);

                current_section.entries.push_back(make_labeled_entry(
                    SectionEntryKind::EnvironmentVariable,
                    signature.empty() ? line.text : signature,
                    text,
                    line
                ));

                diagnostics.push_back(
                    "environment variable (not modeled): " + line.text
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
        confidence -= std::min(
            0.5,
            0.05 * static_cast<double>(diagnostics.size())
        );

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

} // namespace clintrospect::parser
