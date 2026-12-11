#include "clintrospect/query/command_renderer.hpp"

#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/example.hpp"
#include "clintrospect/model/option.hpp"
#include "clintrospect/model/section.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace clintrospect {
namespace {

std::string join(const std::vector<std::string>& parts) {
    std::string result;

    for (const auto& part : parts) {
        if (!result.empty())
            result.push_back(' ');

        result += part;
    }

    return result;
}

std::string option_signature(const Option& option) {
    std::string result;

    if (option.short_name.has_value())
        result = *option.short_name;

    if (option.long_name.has_value()) {
        if (!result.empty())
            result += ", ";

        result += *option.long_name;
    }

    if (option.takes_value) {
        result += ' ';
        result += option.value_name.has_value() ? *option.value_name : "VALUE";
    }

    return result;
}

std::string argument_display(const Argument& argument) {
    std::string result = argument.required
                             ? "<" + argument.name + ">"
                             : "[" + argument.name + "]";

    if (argument.variadic)
        result += "...";

    return result;
}

void append_section_title(
    std::string& output,
    const std::string& title,
    bool leading_blank = true
) {
    if (title.empty())
        return;

    if (leading_blank)
        output.push_back('\n');

    output += title;

    if (output.back() != ':')
        output.push_back(':');

    output.push_back('\n');
}

void append_entry(
    std::string& output,
    const SectionEntry& entry,
    const std::string& indent = "  "
) {
    if (!entry.label.empty()) {
        output += indent;
        output += entry.label;

        if (!entry.description.empty()) {
            output += "  ";
            output += entry.description;
        }

        output.push_back('\n');
        return;
    }

    if (!entry.description.empty()) {
        output += indent;
        output += entry.description;
        output.push_back('\n');
        return;
    }

    for (const auto& line : entry.lines) {
        output += indent;
        output += line;
        output.push_back('\n');
    }
}

bool has_section_kind(const Command& command, SectionKind kind) {
    for (const auto& section : command.sections) {
        if (section.kind == kind)
            return true;
    }

    return false;
}

bool has_untitled_section(const Command& command) {
    for (const auto& section : command.sections) {
        if (section.title.empty())
            return true;
    }

    return false;
}

void append_flat_body(std::string& output, const Command& command) {
    if (!command.description.empty())
        output += command.description + '\n';

    if (command.usage.has_value())
        output += "\nUsage: " + *command.usage + '\n';

    if (!command.arguments.empty()) {
        output += "\nArguments:\n";

        for (const auto& argument : command.arguments) {
            output += "  " + argument_display(argument) + "  " +
                      argument.description + '\n';
        }
    }

    if (!command.options.empty()) {
        output += "\nOptions:\n";

        for (const auto& option : command.options) {
            output += "  " + option_signature(option);

            if (!option.description.empty())
                output += "  " + option.description;

            output.push_back('\n');
        }
    }

    if (!command.global_options.empty()) {
        output += "\nGlobal Options:\n";

        for (const auto& option : command.global_options) {
            output += "  " + option_signature(option);

            if (!option.description.empty())
                output += "  " + option.description;

            output.push_back('\n');
        }
    }

    if (!command.examples.empty()) {
        output += "\nExamples:\n";

        for (const auto& example : command.examples)
            output += "  " + example.command + '\n';
    }
}

void append_missing_normalized_fields(
    std::string& output,
    const Command& command
) {
    const bool description_represented =
        has_untitled_section(command) ||
        has_section_kind(command, SectionKind::Description) ||
        has_section_kind(command, SectionKind::Context);

    if (!description_represented && !command.description.empty())
        output += "\nDescription:\n  " + command.description + '\n';

    if (!has_section_kind(command, SectionKind::Usage) &&
        command.usage.has_value()) {
        output += "\nUsage:\n  " + *command.usage + '\n';
    }

    if (!has_section_kind(command, SectionKind::Arguments) &&
        !command.arguments.empty()) {
        output += "\nArguments:\n";

        for (const auto& argument : command.arguments) {
            output += "  " + argument_display(argument) + "  " +
                      argument.description + '\n';
        }
    }

    if (!has_section_kind(command, SectionKind::Options) &&
        (!command.options.empty() || !command.global_options.empty())) {
        if (!command.options.empty()) {
            output += "\nOptions:\n";

            for (const auto& option : command.options) {
                output += "  " + option_signature(option);

                if (!option.description.empty())
                    output += "  " + option.description;

                output.push_back('\n');
            }
        }

        if (!command.global_options.empty()) {
            output += "\nGlobal Options:\n";

            for (const auto& option : command.global_options) {
                output += "  " + option_signature(option);

                if (!option.description.empty())
                    output += "  " + option.description;

                output.push_back('\n');
            }
        }
    }

    if (!has_section_kind(command, SectionKind::Examples) &&
        !command.examples.empty()) {
        output += "\nExamples:\n";

        for (const auto& example : command.examples)
            output += "  " + example.command + '\n';
    }
}

} // namespace

std::string CommandRenderer::render(const Command& command) const {
    const std::vector<std::string> path =
        command.command_path.empty()
            ? std::vector<std::string>{command.name}
            : command.command_path;

    std::string output = join(path) + '\n';

    if (command.sections.empty()) {
        append_flat_body(output, command);
        return output;
    }

    for (const auto& section : command.sections) {
        if (section.title.empty()) {
            for (const auto& entry : section.entries)
                append_entry(output, entry, "");
            continue;
        }

        append_section_title(output, section.title);

        for (const auto& entry : section.entries)
            append_entry(output, entry);
    }

    append_missing_normalized_fields(output, command);

    return output;
}

std::string CommandRenderer::render_options(const Command& command) const {
    std::string output;
    bool wrote_section = false;

    for (const auto& section : command.sections) {
        if (section.kind != SectionKind::Options)
            continue;

        if (section.entries.empty())
            continue;

        if (wrote_section)
            output.push_back('\n');

        append_section_title(output, section.title, false);

        for (const auto& entry : section.entries)
            append_entry(output, entry);

        wrote_section = true;
    }

    if (wrote_section)
        return output;

    for (const auto& option : command.options) {
        output += "  " + option_signature(option);

        if (!option.description.empty())
            output += "  " + option.description;

        output.push_back('\n');
    }

    for (const auto& option : command.global_options) {
        output += "  " + option_signature(option);

        if (!option.description.empty())
            output += "  " + option.description;

        output.push_back('\n');
    }

    return output;
}

} // namespace clintrospect
