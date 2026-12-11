#pragma once

#include <string>

namespace clintrospect::parser {

// Appends wrapped description lines to an existing description.
class DescriptionContinuationParser {
public:
    static std::string append(
        std::string description,
        const std::string& continuation
    ) {
        if (continuation.empty())
            return description;

        if (description.empty())
            return continuation;

        description.push_back(' ');
        description += continuation;

        return description;
    }
};

} // namespace clintrospect::parser
