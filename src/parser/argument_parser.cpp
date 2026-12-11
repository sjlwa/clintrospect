#include "clintrospect/parser/argument_parser.hpp"

#include "clintrospect/parser/text_utils.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace clintrospect::parser {
namespace {

bool is_placeholder_name(std::string_view name) {
    const std::string lowered = to_lower(name);

    return lowered == "options" || lowered == "option" || lowered == "flags" ||
           lowered == "flag" || lowered == "command" ||
           lowered == "commands" || lowered == "args" || lowered == "argv";
}

bool looks_uppercase_placeholder(std::string_view name) {
    bool has_alpha = false;
    bool has_upper = false;

    for (char c : name) {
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

struct TokenInfo {
    std::string name;
    bool optional = false;
    bool variadic = false;
    bool explicit_placeholder = false;
};

TokenInfo classify_token(std::string token) {
    TokenInfo info;

    if (ends_with(token, "...")) {
        info.variadic = true;
        token.erase(token.size() - 3);
    }

    if (token.size() >= 2 && token.front() == '[' && token.back() == ']') {
        info.optional = true;
        info.explicit_placeholder = true;
        token = token.substr(1, token.size() - 2);
    } else if (
        token.size() >= 2 && token.front() == '<' && token.back() == '>'
    ) {
        info.explicit_placeholder = true;
        token = token.substr(1, token.size() - 2);
    }

    const auto parts = split_whitespace(token);

    if (parts.empty())
        return info;

    info.name = parts.front();

    if (ends_with(info.name, "...")) {
        info.variadic = true;
        info.name.erase(info.name.size() - 3);
    }

    if (info.name.size() >= 2 && info.name.front() == '[' &&
        info.name.back() == ']') {
        info.optional = true;
        info.explicit_placeholder = true;
        info.name = info.name.substr(1, info.name.size() - 2);
    }

    return info;
}

void apply_choices_and_default(
    Argument& argument,
    std::string_view description,
    std::string_view signature
) {
    if (const auto open = signature.find('{'); open != std::string_view::npos) {
        if (const auto close = signature.find('}', open + 1);
            close != std::string_view::npos) {
            argument.choices = split_choice_list(
                signature.substr(open + 1, close - open - 1)
            );
        }
    }

    if (argument.choices.empty())
        argument.choices = extract_choices(description);

    if (!argument.choices.empty())
        argument.value_type = ValueType::Choice;
    else
        argument.value_type = ValueType::String;

    argument.default_value = extract_default(description);
}

} // namespace

std::optional<Argument> ArgumentParser::parse(
    const std::string& line,
    std::size_t index,
    std::vector<std::string>& diagnostics
) const {
    const std::string content = trim(line);

    if (content.empty() || content.front() == '-')
        return std::nullopt;

    auto [signature, description] = split_signature_description(content);

    if (signature.empty())
        return std::nullopt;

    const auto parts = split_whitespace(signature);

    if (parts.empty())
        return std::nullopt;

    TokenInfo info = classify_token(parts.front());

    while (!info.name.empty() && info.name.back() == ':')
        info.name.pop_back();

    if (info.name.empty() || is_placeholder_name(info.name)) {
        if (!info.name.empty())
            diagnostics.push_back("skipped placeholder argument: " + info.name);

        return std::nullopt;
    }

    Argument argument;
    argument.name = info.name;
    argument.description = description;
    argument.required = !info.optional;
    argument.variadic = info.variadic;
    argument.positional_index = index;

    apply_choices_and_default(argument, description, signature);

    return argument;
}

std::vector<Argument> ArgumentParser::parse_usage(const std::string& usage) const {
    std::vector<Argument> arguments;

    for (auto token : split_whitespace(usage)) {
        if (token.empty() || token.front() == '-')
            continue;

        if (!token.empty() && token.back() == ',')
            token.pop_back();

        TokenInfo info = classify_token(token);

        while (!info.name.empty() && info.name.back() == ':')
            info.name.pop_back();

        if (info.name.empty() || is_placeholder_name(info.name))
            continue;

        const bool placeholder = info.explicit_placeholder || info.variadic ||
                                 looks_uppercase_placeholder(info.name);

        if (!placeholder)
            continue;

        const bool duplicate = std::any_of(
            arguments.begin(),
            arguments.end(),
            [&](const Argument& existing) {
                return existing.name == info.name;
            }
        );

        if (duplicate)
            continue;

        Argument argument;
        argument.name = info.name;
        argument.required = !info.optional;
        argument.variadic = info.variadic;
        argument.positional_index = arguments.size();
        argument.value_type = ValueType::String;

        arguments.push_back(std::move(argument));
    }

    return arguments;
}

} // namespace clintrospect::parser
