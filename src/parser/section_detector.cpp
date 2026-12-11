#include "clintrospect/parser/section_detector.hpp"

#include "clintrospect/parser/text_utils.hpp"

#include <cctype>
#include <utility>

namespace clintrospect::parser {
namespace {

bool starts_with_uppercase(std::string_view title) {
    for (char c : title) {
        const auto uc = static_cast<unsigned char>(c);

        if (std::isalpha(uc))
            return std::isupper(uc) != 0;

        if (!std::isdigit(uc))
            return false;
    }

    return false;
}

bool has_sentence_punctuation(std::string_view title) {
    if (title.empty())
        return false;

    const char last = title.back();

    return last == '.' || last == ',' || last == ';' || last == '!' ||
           last == '?';
}

bool has_prose_punctuation(std::string_view title) {
    return title.find('(') != std::string_view::npos ||
           title.find(')') != std::string_view::npos ||
           title.find(',') != std::string_view::npos;
}

bool is_known_heading_word(std::string_view title) {
    const std::string lowered = to_lower(title);

    static constexpr std::string_view names[] = {
        "usage",
        "synopsis",
        "description",
        "options",
        "option",
        "flags",
        "arguments",
        "argument",
        "parameters",
        "positional arguments",
        "commands",
        "command",
        "subcommands",
        "subgroups",
        "groups",
        "group",
        "examples",
        "example",
        "environment",
        "environment variables",
    };

    for (const auto name : names) {
        if (lowered == name)
            return true;
    }

    return false;
}

} // namespace

SectionHeading SectionDetector::detect(
    const std::string& line,
    std::size_t baseline,
    const std::string* next_nonempty
) const {
    if (leading_indent(line) != baseline)
        return {};

    const std::string trimmed = trim(line);

    if (trimmed.empty())
        return {};

    const char first = trimmed.front();

    if (first == '-' || first == '$' || first == '#' || first == '*' ||
        first == '<' || first == '[' || first == ']')
        return {};

    std::string title = trimmed;
    std::string inline_content;

    const auto colon = trimmed.find(':');

    if (colon != std::string::npos) {
        title = trim(std::string_view(trimmed).substr(0, colon));
        inline_content = trim(std::string_view(trimmed).substr(colon + 1));
    }

    if (title.empty())
        return {};

    if (split_whitespace(title).size() > 4)
        return {};

    if (has_sentence_punctuation(title) || has_prose_punctuation(title))
        return {};

    if (colon == std::string::npos) {
        if (!starts_with_uppercase(title) && !is_known_heading_word(title))
            return {};

        if (next_nonempty == nullptr ||
            leading_indent(*next_nonempty) <= leading_indent(line))
            return {};
    }

    SectionHeading heading;
    heading.is_heading = true;
    heading.title = std::move(title);
    heading.inline_content = std::move(inline_content);

    return heading;
}

} // namespace clintrospect::parser
