#include "clintrospect/cli/command_line.hpp"

#include <cctype>
#include <string>
#include <utility>
#include <vector>

namespace clintrospect::cli {
namespace {

bool is_space(char character) {
    return std::isspace(static_cast<unsigned char>(character)) != 0;
}

bool is_help_marker(const std::string& token) {
    return token == "--help" || token == "-h";
}

} // namespace

Result<std::vector<std::string>> split_command_line(std::string_view text) {
    Result<std::vector<std::string>> result;

    std::vector<std::string> tokens;
    std::string current;
    bool in_token = false;
    bool in_single_quotes = false;
    bool in_double_quotes = false;

    for (std::size_t i = 0; i < text.size(); ++i) {
        const char character = text[i];

        if (in_single_quotes) {
            if (character == '\'')
                in_single_quotes = false;
            else
                current.push_back(character);

            in_token = true;
            continue;
        }

        if (in_double_quotes) {
            if (character == '"') {
                in_double_quotes = false;
            } else if (character == '\\' && i + 1 < text.size()) {
                current.push_back(text[++i]);
            } else {
                current.push_back(character);
            }

            in_token = true;
            continue;
        }

        if (is_space(character)) {
            if (in_token) {
                tokens.push_back(std::move(current));
                current.clear();
                in_token = false;
            }

            continue;
        }

        if (character == '\'') {
            in_single_quotes = true;
            in_token = true;
            continue;
        }

        if (character == '"') {
            in_double_quotes = true;
            in_token = true;
            continue;
        }

        if (character == '\\') {
            if (i + 1 < text.size())
                current.push_back(text[++i]);
            else
                current.push_back(character);

            in_token = true;
            continue;
        }

        current.push_back(character);
        in_token = true;
    }

    if (in_single_quotes) {
        result.error = make_error(
            ErrorCode::InvalidArgument,
            "unterminated single quote in command"
        );
        return result;
    }

    if (in_double_quotes) {
        result.error = make_error(
            ErrorCode::InvalidArgument,
            "unterminated double quote in command"
        );
        return result;
    }

    if (in_token)
        tokens.push_back(std::move(current));

    result.value = std::move(tokens);
    return result;
}

Result<InspectTarget> parse_inspect_target(
    const std::vector<std::string>& positionals
) {
    Result<InspectTarget> result;

    std::vector<std::string> tokens;

    for (const auto& positional : positionals) {
        auto split = split_command_line(positional);

        if (!split.ok()) {
            result.error = std::move(split.error);
            return result;
        }

        tokens.insert(
            tokens.end(),
            split.value.begin(),
            split.value.end()
        );
    }

    if (!tokens.empty() && is_help_marker(tokens.back()))
        tokens.pop_back();

    if (tokens.empty()) {
        result.error = make_error(
            ErrorCode::InvalidArgument,
            "inspect requires a command"
        );
        return result;
    }

    InspectTarget target;
    target.executable = tokens.front();

    if (target.executable.empty()) {
        result.error = make_error(
            ErrorCode::InvalidArgument,
            "inspect requires a non-empty executable"
        );
        return result;
    }

    for (std::size_t i = 1; i < tokens.size(); ++i) {
        const std::string& token = tokens[i];

        if (token.empty()) {
            result.error = make_error(
                ErrorCode::InvalidArgument,
                "empty command path element in inspect target"
            );
            return result;
        }

        if (token.front() == '-') {
            result.error = make_error(
                ErrorCode::InvalidArgument,
                "unsupported option in inspect target: " + token +
                    " (only a trailing --help or -h is accepted)"
            );
            return result;
        }

        target.command_path.push_back(token);
    }

    result.value = std::move(target);
    return result;
}

} // namespace clintrospect::cli
