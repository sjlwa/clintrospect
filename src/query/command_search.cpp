#include "clintrospect/query/command_search.hpp"

#include <algorithm>
#include <cctype>

namespace clintrospect::search {
namespace {

std::string lower(std::string_view value) {
    std::string result(value);

    std::transform(
        result.begin(),
        result.end(),
        result.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); }
    );

    return result;
}

} // namespace

bool text_matches(
    std::string_view text,
    std::string_view query,
    bool prefix_only
) {
    if (query.empty())
        return true;

    const std::string haystack = lower(text);
    const std::string needle = lower(query);

    if (prefix_only)
        return haystack.rfind(needle, 0) == 0;

    return haystack.find(needle) != std::string::npos;
}

} // namespace clintrospect::search
