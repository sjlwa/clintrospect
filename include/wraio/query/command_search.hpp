#pragma once

#include "wraio/model/command.hpp"
#include "wraio/model/option.hpp"

#include <string>
#include <string_view>
#include <vector>

namespace wraio {

struct CommandMatch {
    std::vector<std::string> path;
    const Command* command = nullptr;
};

struct OptionMatch {
    std::vector<std::string> command_path;
    const Option* option = nullptr;
    bool global = false;
};

namespace search {

// Case-insensitive substring or prefix match.
bool text_matches(
    std::string_view text,
    std::string_view query,
    bool prefix_only
);

} // namespace search

} // namespace wraio
