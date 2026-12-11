#pragma once

#include <optional>
#include <string>

namespace clintrospect {

struct Example {
    std::string command;
    std::string description;
    std::optional<std::string> source;
};

} // namespace clintrospect
