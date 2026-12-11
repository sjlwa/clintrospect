#include "clintrospect/parser/usage_parser.hpp"

#include "clintrospect/parser/text_utils.hpp"

namespace clintrospect::parser {

std::string UsageParser::parse(const std::vector<std::string>& lines) const {
    std::string usage;

    for (const auto& line : lines) {
        const std::string trimmed = trim(line);

        if (trimmed.empty())
            continue;

        if (!usage.empty())
            usage.push_back(' ');

        usage += trimmed;
    }

    if (usage.empty())
        return usage;

    const std::string lowered = to_lower(usage);

    if (starts_with(lowered, "usage:"))
        usage = trim(std::string_view(usage).substr(6));
    else if (starts_with(lowered, "usage "))
        usage = trim(std::string_view(usage).substr(6));

    std::string collapsed;
    bool previous_space = false;

    for (char c : usage) {
        if (is_space(c)) {
            if (!previous_space)
                collapsed.push_back(' ');

            previous_space = true;
        } else {
            collapsed.push_back(c);
            previous_space = false;
        }
    }

    return trim(collapsed);
}

} // namespace clintrospect::parser
