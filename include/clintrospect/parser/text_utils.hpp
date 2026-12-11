#pragma once

#include <algorithm>
#include <cctype>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace clintrospect::parser {

inline bool is_space(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n' || c == '\v' ||
           c == '\f';
}

inline std::string trim(std::string_view value) {
    std::size_t first = 0;

    while (first < value.size() && is_space(value[first]))
        ++first;

    std::size_t last = value.size();

    while (last > first && is_space(value[last - 1]))
        --last;

    return std::string(value.substr(first, last - first));
}

inline std::string to_lower(std::string_view value) {
    std::string lowered(value);

    std::transform(
        lowered.begin(),
        lowered.end(),
        lowered.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); }
    );

    return lowered;
}

inline bool starts_with(std::string_view value, std::string_view prefix) {
    return value.size() >= prefix.size() &&
           value.compare(0, prefix.size(), prefix) == 0;
}

inline bool ends_with(std::string_view value, std::string_view suffix) {
    return value.size() >= suffix.size() &&
           value.compare(value.size() - suffix.size(), suffix.size(), suffix) ==
               0;
}

inline std::size_t leading_indent(std::string_view value) {
    std::size_t i = 0;

    while (i < value.size() && (value[i] == ' ' || value[i] == '\t'))
        ++i;

    return i;
}

inline std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;

    if (text.empty())
        return lines;

    std::size_t start = 0;

    while (start <= text.size()) {
        const auto end = text.find('\n', start);

        if (end == std::string::npos) {
            lines.push_back(text.substr(start));
            break;
        }

        std::string line = text.substr(start, end - start);

        if (!line.empty() && line.back() == '\r')
            line.pop_back();

        lines.push_back(std::move(line));
        start = end + 1;

        if (start == text.size())
            break;
    }

    return lines;
}

inline std::vector<std::string> split_whitespace(std::string_view value) {
    std::vector<std::string> tokens;
    std::size_t i = 0;

    while (i < value.size()) {
        while (i < value.size() && is_space(value[i]))
            ++i;

        std::size_t j = i;

        while (j < value.size() && !is_space(value[j]))
            ++j;

        if (j > i)
            tokens.emplace_back(value.substr(i, j - i));

        i = j;
    }

    return tokens;
}

// Splits an entry into its signature and description. Supported separators
// are "name : description", "name: description", and the usual tab or
// two-or-more-space gap. A leading ':' is removed from the description.
inline std::pair<std::string, std::string> split_signature_description(
    std::string_view line
) {
    std::size_t gap = std::string_view::npos;

    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] != ' ' && line[i] != '\t')
            continue;

        std::size_t j = i;

        while (j < line.size() && (line[j] == ' ' || line[j] == '\t'))
            ++j;

        if ((j - i) >= 2 || line[i] == '\t') {
            gap = i;
            break;
        }

        i = j;
    }

    std::size_t first_space = std::string_view::npos;

    for (std::size_t i = 0; i < line.size(); ++i) {
        if (line[i] == ' ' || line[i] == '\t') {
            first_space = i;
            break;
        }
    }

    std::size_t colon = std::string_view::npos;

    for (std::size_t i = 1; i < line.size(); ++i) {
        if (line[i] != ':')
            continue;

        const bool previous_space = line[i - 1] == ' ' || line[i - 1] == '\t';
        const bool next_space =
            i + 1 >= line.size() || line[i + 1] == ' ' || line[i + 1] == '\t';
        const bool attached_to_first_token =
            !previous_space && next_space && i + 1 == first_space;

        if ((previous_space && next_space) || attached_to_first_token) {
            colon = i;
            break;
        }
    }

    if (colon != std::string_view::npos &&
        (gap == std::string_view::npos || colon < gap)) {
        return {
            trim(line.substr(0, colon)),
            trim(line.substr(colon + 1))
        };
    }

    std::string description;

    std::string_view signature = line;

    if (gap != std::string_view::npos) {
        signature = line.substr(0, gap);
        description = trim(line.substr(gap));
    }

    while (!description.empty() && description.front() == ':')
        description.erase(description.begin());

    return {trim(signature), trim(description)};
}

inline std::vector<std::string> split_choice_list(std::string_view inner) {
    std::vector<std::string> result;
    std::string buffer;

    auto flush = [&]() {
        std::string value = trim(buffer);

        if (!value.empty()) {
            if (value.size() >= 2 &&
                ((value.front() == '"' && value.back() == '"') ||
                 (value.front() == '\'' && value.back() == '\'') ||
                 (value.front() == '`' && value.back() == '`'))) {
                value = value.substr(1, value.size() - 2);
            }

            if (!value.empty() &&
                std::find(result.begin(), result.end(), value) ==
                    result.end()) {
                result.push_back(std::move(value));
            }
        }

        buffer.clear();
    };

    for (char c : inner) {
        if (c == ',' || c == '|')
            flush();
        else
            buffer.push_back(c);
    }

    flush();

    return result;
}

inline std::vector<std::string> extract_choices(std::string_view description) {
    const std::string desc(description);

    if (const auto open = desc.find('{'); open != std::string::npos) {
        if (const auto close = desc.find('}', open + 1);
            close != std::string::npos) {
            auto choices = split_choice_list(
                std::string_view(desc).substr(open + 1, close - open - 1)
            );

            if (choices.size() >= 2)
                return choices;
        }
    }

    const std::string lowered = to_lower(desc);

    if (const auto pos = lowered.find("one of:");
        pos != std::string::npos) {
        const auto start = pos + 7;
        const auto end = desc.find_first_of(")]", start);

        auto choices = split_choice_list(std::string_view(desc).substr(
            start,
            (end == std::string::npos ? desc.size() : end) - start
        ));

        if (choices.size() >= 2)
            return choices;
    }

    if (const auto open = desc.find('('); open != std::string::npos) {
        if (const auto close = desc.find(')', open + 1);
            close != std::string::npos) {
            const auto inner =
                std::string_view(desc).substr(open + 1, close - open - 1);

            if (inner.find('|') != std::string_view::npos) {
                auto choices = split_choice_list(inner);

                if (choices.size() >= 2)
                    return choices;
            }
        }
    }

    return {};
}

inline std::optional<std::string> extract_default(
    std::string_view description
) {
    const std::string desc(description);
    const std::string lowered = to_lower(desc);

    std::size_t pos = lowered.find("default");

    while (pos != std::string::npos) {
        std::size_t i = pos + 7;

        while (i < desc.size() && is_space(desc[i]))
            ++i;

        if (i < desc.size() && (desc[i] == ':' || desc[i] == '=')) {
            ++i;

            while (i < desc.size() && is_space(desc[i]))
                ++i;
        } else if (i + 2 <= desc.size() && lowered.compare(i, 2, "is") == 0) {
            i += 2;

            while (i < desc.size() && is_space(desc[i]))
                ++i;
        }

        if (i < desc.size()) {
            std::size_t j = i;

            while (j < desc.size() && desc[j] != ')' && desc[j] != ']' &&
                   desc[j] != ',') {
                ++j;
            }

            std::string value = trim(std::string_view(desc).substr(i, j - i));

            while (!value.empty() && value.back() == '.')
                value.pop_back();

            if (value.size() >= 2 &&
                ((value.front() == '"' && value.back() == '"') ||
                 (value.front() == '\'' && value.back() == '\''))) {
                value = value.substr(1, value.size() - 2);
            }

            if (!value.empty())
                return value;
        }

        pos = lowered.find("default", pos + 7);
    }

    return std::nullopt;
}

} // namespace clintrospect::parser
