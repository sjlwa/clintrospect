#pragma once

#include "wraio/core/errors.hpp"

#include <nlohmann/json.hpp>

namespace wraio {

// Validates the shape and schema version of a stored CLI document.
class SchemaValidator {
public:
    static Error validate(const nlohmann::json& document);
};

} // namespace wraio
