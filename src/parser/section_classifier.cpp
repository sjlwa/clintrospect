#include "clintrospect/parser/section_classifier.hpp"

#include "clintrospect/parser/text_utils.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>
#include <utility>

namespace clintrospect::parser {
namespace {

constexpr std::size_t kNoIndent = static_cast<std::size_t>(-1);

bool contains(std::string_view text, std::string_view needle) {
    return text.find(needle) != std::string_view::npos;
}

bool is_bracket_marker(std::string_view token) {
    return token.size() >= 2 && token.front() == '[' && token.back() == ']';
}

bool looks_like_metavar(std::string_view token) {
    if (token.size() >= 2 &&
        ((token.front() == '<' && token.back() == '>') ||
         (token.front() == '[' && token.back() == ']'))) {
        return true;
    }

    if (contains(token, "..."))
        return true;

    bool has_alpha = false;
    bool has_upper = false;

    for (char c : token) {
        const auto uc = static_cast<unsigned char>(c);

        if (std::isalpha(uc)) {
            has_alpha = true;

            if (std::isupper(uc))
                has_upper = true;
            else
                return false;
        } else if (!std::isdigit(uc) && c != '_' && c != '-') {
            return false;
        }
    }

    return has_alpha && has_upper;
}

bool valid_command_token(std::string_view token) {
    if (token.empty() || token.front() == '-' || token.front() == '<' ||
        token.front() == '[') {
        return false;
    }

    for (char c : token) {
        if (is_space(c) || c == ':' || c == '[' || c == ']')
            return false;
    }

    return true;
}

struct EntryInfo {
    std::string signature;
    std::string description;
    std::vector<std::string> tokens;
    bool has_alias = false;
    bool command_like = false;
    bool metavar_like = false;
};

EntryInfo inspect_entry(std::string_view text) {
    EntryInfo info;

    auto [signature, description] = split_signature_description(text);
    info.signature = std::move(signature);
    info.description = std::move(description);

    info.has_alias = contains(info.signature, ",") ||
                     contains(info.signature, "|");

    std::string normalized = info.signature;

    std::replace(normalized.begin(), normalized.end(), ',', ' ');
    std::replace(normalized.begin(), normalized.end(), '|', ' ');

    info.tokens = split_whitespace(normalized);

    if (info.tokens.empty())
        return info;

    info.metavar_like = looks_like_metavar(info.tokens.front());

    if (info.metavar_like)
        return info;

    if (!valid_command_token(info.tokens.front()))
        return info;

    const bool bracket_marker =
        info.tokens.size() == 2 && is_bracket_marker(info.tokens[1]);

    info.command_like = info.tokens.size() == 1 || bracket_marker ||
                        info.has_alias;

    return info;
}

bool is_context_title(std::string_view lowered) {
    return lowered == "group" || lowered == "command";
}

bool has_semantic_hint(std::string_view lowered) {
    static constexpr std::string_view hints[] = {
        "usage",
        "synopsis",
        "example",
        "environment",
        "env",
        "option",
        "flag",
        "argument",
        "parameter",
        "positional",
        "command",
        "subcommand",
        "group",
        "description",
        "about",
    };

    for (const auto hint : hints) {
        if (contains(lowered, hint))
            return true;
    }

    return false;
}

} // namespace

SectionDecision SectionClassifier::classify(const HelpBlock& block) const {
    const std::string lowered = to_lower(block.title);

    if (contains(lowered, "usage") || contains(lowered, "synopsis"))
        return {HelpSection::Usage, false};

    if (contains(lowered, "example"))
        return {HelpSection::Examples, false};

    if (contains(lowered, "environment") || lowered == "env" ||
        contains(lowered, "env var")) {
        return {HelpSection::EnvironmentVariables, false};
    }

    std::size_t base = kNoIndent;

    for (const auto& line : block.lines) {
        if (trim(line.text).empty())
            continue;

        base = line.indent;
        break;
    }

    if (base == kNoIndent)
        return {HelpSection::Unknown, false};

    std::vector<EntryInfo> entries;

    for (const auto& line : block.lines) {
        if (line.indent != base)
            continue;

        const std::string text = trim(line.text);

        if (text.empty())
            continue;

        entries.push_back(inspect_entry(text));
    }

    if (entries.empty())
        return {HelpSection::Unknown, false};

    std::size_t option_like = 0;
    std::size_t command_like = 0;
    std::size_t metavar_like = 0;

    for (const auto& entry : entries) {
        if (!entry.signature.empty() && entry.signature.front() == '-')
            ++option_like;

        if (entry.command_like)
            ++command_like;

        if (entry.metavar_like)
            ++metavar_like;
    }

    if (option_like * 2 >= entries.size())
        return {HelpSection::Options, contains(lowered, "global")};

    if (entries.size() == 1 && is_context_title(lowered))
        return {HelpSection::Context, false};

    if (!has_semantic_hint(lowered) && entries.size() == 1 &&
        !entries.front().description.empty() &&
        entries.front().tokens.size() >= 2 && !entries.front().has_alias) {
        const bool bracket_marker =
            entries.front().tokens.size() == 2 &&
            is_bracket_marker(entries.front().tokens[1]);

        if (!bracket_marker)
            return {HelpSection::Context, false};
    }

    if (contains(lowered, "argument") || contains(lowered, "parameter") ||
        contains(lowered, "positional")) {
        return {HelpSection::Arguments, false};
    }

    if (contains(lowered, "command") || contains(lowered, "subcommand"))
        return {HelpSection::Commands, false};

    if (contains(lowered, "description") || contains(lowered, "about"))
        return {HelpSection::Description, false};

    if (command_like > 0 && command_like >= metavar_like)
        return {HelpSection::Commands, false};

    if (metavar_like > 0)
        return {HelpSection::Arguments, false};

    return {HelpSection::Other, false};
}

} // namespace clintrospect::parser
