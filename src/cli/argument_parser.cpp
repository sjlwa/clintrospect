#include "clintrospect/cli/argument_parser.hpp"

#include <utility>

namespace clintrospect::cli {

ArgumentParser::ArgumentParser(
    std::set<std::string> value_options,
    std::set<std::string> flag_options
)
    : value_options_(std::move(value_options)),
      flag_options_(std::move(flag_options)) {
}

Result<ParsedArguments> ArgumentParser::parse(
    const std::vector<std::string>& arguments
) const {
    Result<ParsedArguments> result;

    bool options_ended = false;

    for (std::size_t i = 0; i < arguments.size(); ++i) {
        const std::string& argument = arguments[i];

        if (options_ended) {
            result.value.positionals.push_back(argument);
            continue;
        }

        if (argument == "--") {
            options_ended = true;
            continue;
        }

        const bool long_option =
            argument.size() > 2 && argument[0] == '-' && argument[1] == '-';
        const bool short_option =
            argument.size() >= 2 && argument[0] == '-' && argument[1] != '-';

        if (!long_option && !short_option) {
            result.value.positionals.push_back(argument);
            continue;
        }

        std::string name = argument;
        std::string inline_value;
        bool has_inline_value = false;

        if (long_option) {
            if (const auto equal = argument.find('=');
                equal != std::string::npos) {
                name = argument.substr(0, equal);
                inline_value = argument.substr(equal + 1);
                has_inline_value = true;
            }
        }

        if (value_options_.find(name) != value_options_.end()) {
            if (has_inline_value) {
                result.value.values[name] = inline_value;
                continue;
            }

            if (i + 1 >= arguments.size()) {
                result.error = make_error(
                    ErrorCode::InvalidArgument,
                    "missing value for option " + name
                );
                return result;
            }

            result.value.values[name] = arguments[++i];
            continue;
        }

        if (flag_options_.find(name) != flag_options_.end()) {
            if (has_inline_value) {
                result.error = make_error(
                    ErrorCode::InvalidArgument,
                    "option " + name + " does not take a value"
                );
                return result;
            }

            result.value.flags.insert(name);
            continue;
        }

        result.error = make_error(
            ErrorCode::InvalidArgument,
            "unknown option: " + name
        );
        return result;
    }

    return result;
}

} // namespace clintrospect::cli
