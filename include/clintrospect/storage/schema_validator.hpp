#pragma once

#include "clintrospect/core/errors.hpp"

#include <nlohmann/json.hpp>

namespace clintrospect {

// Validates the shape and schema version of a stored CLI document.
class SchemaValidator {
public:
    static Error validate(const nlohmann::json& document);
};

} // namespace clintrospect
