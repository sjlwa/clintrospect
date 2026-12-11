#pragma once

#include "wraio/core/types.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace wraio {

struct Argument {
    std::string name;
    std::string description;

    bool required = false;
    bool variadic = false;

    ValueType value_type = ValueType::Unknown;
    std::vector<std::string> choices;
    std::optional<std::string> default_value;

    std::size_t positional_index = 0;
};

} // namespace wraio
