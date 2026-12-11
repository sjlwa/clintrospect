#pragma once

#include "clintrospect/core/metadata.hpp"
#include "clintrospect/core/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace clintrospect {

struct Option {
    std::optional<std::string> short_name;
    std::optional<std::string> long_name;
    std::string description;
    std::optional<std::string> value_name;

    ValueType value_type = ValueType::Unknown;

    bool required = false;
    bool takes_value = false;
    bool repeatable = false;

    std::vector<std::string> choices;
    std::optional<std::string> default_value;

    OptionScope scope = OptionScope::Local;
};

} // namespace clintrospect
