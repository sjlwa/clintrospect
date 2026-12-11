#pragma once

#include "clintrospect/core/errors.hpp"

#include <map>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace clintrospect::cli {

struct ParsedArguments {
    std::vector<std::string> positionals;
    std::map<std::string, std::string> values;
    std::set<std::string> flags;

    bool has_flag(const std::string& name) const {
        return flags.find(name) != flags.end();
    }

    std::optional<std::string> value(const std::string& name) const {
        const auto it = values.find(name);
        return it == values.end() ? std::nullopt : std::optional(it->second);
    }
};

// Small parser for CLINTROSPECT's own command line. Supports "--name value",
// "--name=value", boolean flags, and "--" to end option parsing.
class ArgumentParser {
public:
    ArgumentParser(
        std::set<std::string> value_options,
        std::set<std::string> flag_options
    );

    Result<ParsedArguments> parse(
        const std::vector<std::string>& arguments
    ) const;

private:
    std::set<std::string> value_options_;
    std::set<std::string> flag_options_;
};

} // namespace clintrospect::cli
