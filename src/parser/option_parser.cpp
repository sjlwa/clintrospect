#include "clintrospect/parser/option_parser.hpp"

#include "clintrospect/parser/text_utils.hpp"

#include <algorithm>
#include <string_view>

namespace clintrospect::parser {
namespace {

std::string strip_value_decoration(std::string value, bool& variadic) {
    while (!value.empty() && value.back() == ',')
        value.pop_back();

    if (ends_with(value, "...")) {
        variadic = true;
        value.erase(value.size() - 3);
    }

    if (value.size() >= 2) {
        const char front = value.front();
        const char back = value.back();

        if ((front == '<' && back == '>') || (front == '[' && back == ']'))
            value = value.substr(1, value.size() - 2);
    }

    return value;
}

bool value_looks_like_path(std::string_view name) {
    const std::string lowered = to_lower(name);

    return lowered.find("path") != std::string::npos ||
           lowered.find("file") != std::string::npos ||
           lowered.find("dir") != std::string::npos;
}

} // namespace

std::optional<Option> OptionParser::parse(
    const std::string& line,
    OptionScope scope,
    std::vector<std::string>& diagnostics
) const {
    const std::string content = trim(line);

    if (content.empty() || content.front() != '-')
        return std::nullopt;

    auto [signature, description] = split_signature_description(content);

    if (signature.empty() || signature.front() != '-')
        return std::nullopt;

    Option option;
    option.description = description;
    option.scope = scope;

    std::string normalized;
    bool in_braces = false;

    for (char c : signature) {
        if (c == '{')
            in_braces = true;
        else if (c == '}')
            in_braces = false;

        if ((c == ',' || c == '|') && !in_braces)
            normalized.push_back(' ');
        else
            normalized.push_back(c);
    }

    const auto tokens = split_whitespace(normalized);
    bool have_value = false;

    for (std::string token : tokens) {
        if (token.empty())
            continue;

        while (!token.empty() && token.back() == ',')
            token.pop_back();

        if (token.empty())
            continue;

        if (ends_with(token, "...")) {
            option.repeatable = true;
            token.erase(token.size() - 3);
        }

        if (token.empty())
            continue;

        if (token.front() == '{' && token.back() == '}') {
            option.choices = split_choice_list(
                std::string_view(token).substr(1, token.size() - 2)
            );

            if (!option.choices.empty()) {
                option.takes_value = true;
                option.value_type = ValueType::Choice;

                if (!option.value_name.has_value())
                    option.value_name = "VALUE";
            }

            have_value = true;
            continue;
        }

        if (token.size() > 2 && token[0] == '-' && token[1] == '-') {
            const auto equal = token.find('=');
            std::string name =
                equal == std::string::npos ? token : token.substr(0, equal);

            while (!name.empty() && (name.back() == '[' || name.back() == ','))
                name.pop_back();

            if (!option.long_name.has_value())
                option.long_name = name;

            if (equal != std::string::npos) {
                bool variadic = false;
                const std::string value =
                    strip_value_decoration(token.substr(equal + 1), variadic);

                option.takes_value = true;
                option.value_name = value;
                have_value = true;

                if (variadic)
                    option.repeatable = true;
            }

            continue;
        }

        if (token.size() >= 2 && token.front() == '-') {
            if (!option.short_name.has_value())
                option.short_name = token;

            continue;
        }

        bool variadic = false;
        const std::string value = strip_value_decoration(token, variadic);

        if (value.empty())
            continue;

        if (!have_value || !option.value_name.has_value())
            option.value_name = value;

        option.takes_value = true;
        have_value = true;

        if (variadic)
            option.repeatable = true;
    }

    if (option.long_name.has_value() || option.short_name.has_value()) {
        // valid option
    } else {
        diagnostics.push_back("option without a name: " + content);
        return std::nullopt;
    }

    if (option.choices.empty())
        option.choices = extract_choices(description);

    if (!option.choices.empty()) {
        option.value_type = ValueType::Choice;

        if (!option.takes_value) {
            option.takes_value = true;
            have_value = true;
        }
    } else if (!option.takes_value) {
        option.value_type = ValueType::Boolean;
    } else if (option.value_name.has_value() &&
               value_looks_like_path(*option.value_name)) {
        option.value_type = ValueType::Path;
    } else {
        option.value_type = ValueType::String;
    }

    option.default_value = extract_default(description);

    const std::string lowered = to_lower(description);

    if (lowered.find("multiple times") != std::string::npos ||
        lowered.find("repeatable") != std::string::npos) {
        option.repeatable = true;
    }

    if (lowered.find("(required)") != std::string::npos)
        option.required = true;

    (void)have_value;

    return option;
}

} // namespace clintrospect::parser
