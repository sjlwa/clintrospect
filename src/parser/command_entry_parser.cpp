#include "clintrospect/parser/command_entry_parser.hpp"

#include "clintrospect/parser/text_utils.hpp"

#include <algorithm>

namespace clintrospect::parser {
namespace {

bool valid_command_name(const std::string& name) {
    if (name.empty() || name.front() == '-')
        return false;

    for (char c : name) {
        if (is_space(c) || c == ':' || c == '[' || c == ']')
            return false;
    }

    return true;
}

} // namespace

std::optional<Command> CommandEntryParser::parse(const std::string& line) const {
    const std::string content = trim(line);

    if (content.empty() || content.front() == '-')
        return std::nullopt;

    auto [signature, description] = split_signature_description(content);

    if (signature.empty())
        return std::nullopt;

    const bool has_aliases =
        signature.find(',') != std::string::npos ||
        signature.find('|') != std::string::npos;

    std::string normalized = signature;
    std::replace(normalized.begin(), normalized.end(), ',', ' ');
    std::replace(normalized.begin(), normalized.end(), '|', ' ');

    const auto tokens = split_whitespace(normalized);

    if (tokens.empty())
        return std::nullopt;

    // Prose lines that happen to contain several words are not command entries.
    if (tokens.size() > 2 && !has_aliases)
        return std::nullopt;

    std::string name = tokens.front();

    while (!name.empty() && name.back() == ':')
        name.pop_back();

    if (!valid_command_name(name))
        return std::nullopt;

    Command command;
    command.name = std::move(name);
    command.description = description;

    return command;
}

} // namespace clintrospect::parser
