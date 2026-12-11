#pragma once

#include "clintrospect/core/types.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

namespace clintrospect {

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

} // namespace clintrospect
