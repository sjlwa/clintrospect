#include "wraio/storage/schema_validator.hpp"

#include "wraio/core/metadata.hpp"

#include <string>

namespace wraio {
namespace {

using nlohmann::json;

Error validate_string(const json& object, const char* key, const std::string& where) {
    if (!object.contains(key))
        return make_error(
            ErrorCode::SchemaError,
            where + ": missing field '" + key + "'"
        );

    if (!object[key].is_string())
        return make_error(
            ErrorCode::SchemaError,
            where + ": field '" + key + "' must be a string"
        );

    return {};
}

Error validate_optional_object(const json& object, const char* key, const std::string& where) {
    if (object.contains(key) && !object[key].is_null() && !object[key].is_object())
        return make_error(
            ErrorCode::SchemaError,
            where + ": field '" + key + "' must be an object"
        );

    return {};
}

Error validate_optional_array(const json& object, const char* key, const std::string& where) {
    if (object.contains(key) && !object[key].is_null() && !object[key].is_array())
        return make_error(
            ErrorCode::SchemaError,
            where + ": field '" + key + "' must be an array"
        );

    return {};
}

Error validate_metadata(const json& object, const std::string& where) {
    if (object.contains("discovery") && !object["discovery"].is_null()) {
        if (!object["discovery"].is_object())
            return make_error(
                ErrorCode::SchemaError,
                where + ": field 'discovery' must be an object"
            );

        const auto& discovery = object["discovery"];

        if (discovery.contains("diagnostics") &&
            !discovery["diagnostics"].is_null() &&
            !discovery["diagnostics"].is_array()) {
            return make_error(
                ErrorCode::SchemaError,
                where + ": discovery.diagnostics must be an array"
            );
        }
    }

    return {};
}

Error validate_command(const json& command, const std::string& where) {
    if (!command.is_object())
        return make_error(
            ErrorCode::SchemaError,
            where + ": command must be an object"
        );

    if (auto error = validate_string(command, "name", where); error)
        return error;

    if (command.contains("usage") && !command["usage"].is_null() &&
        !command["usage"].is_string()) {
        return make_error(
            ErrorCode::SchemaError,
            where + ": field 'usage' must be a string or null"
        );
    }

    for (const char* key :
         {"options", "global_options", "arguments", "examples"}) {
        if (auto error = validate_optional_array(command, key, where); error)
            return error;
    }

    if (auto error = validate_optional_object(command, "discovery", where);
        error) {
        return error;
    }

    if (auto error = validate_metadata(command, where); error)
        return error;

    const char* subcommands_key = command.contains("subcommands")
                                      ? "subcommands"
                                      : (command.contains("commands")
                                             ? "commands"
                                             : nullptr);

    if (subcommands_key != nullptr) {
        if (!command[subcommands_key].is_array())
            return make_error(
                ErrorCode::SchemaError,
                where + ": field '" + subcommands_key + "' must be an array"
            );

        std::size_t index = 0;

        for (const auto& child : command[subcommands_key]) {
            if (auto error = validate_command(
                    child,
                    where + ".subcommands[" + std::to_string(index) + "]"
                );
                error) {
                return error;
            }

            ++index;
        }
    }

    return {};
}

} // namespace

Error SchemaValidator::validate(const json& document) {
    if (!document.is_object())
        return make_error(
            ErrorCode::SchemaError,
            "document must be a JSON object"
        );

    if (!document.contains("schema_version"))
        return make_error(
            ErrorCode::SchemaError,
            "missing field 'schema_version'"
        );

    if (!document["schema_version"].is_number_integer())
        return make_error(
            ErrorCode::SchemaError,
            "field 'schema_version' must be an integer"
        );

    const int version = document["schema_version"].get<int>();

    if (version != kSchemaVersion)
        return make_error(
            ErrorCode::SchemaError,
            "unsupported schema version " + std::to_string(version) +
                " (expected " + std::to_string(kSchemaVersion) + ")"
        );

    if (auto error = validate_string(document, "executable", "document"); error)
        return error;

    if (!document.contains("root"))
        return make_error(ErrorCode::SchemaError, "missing field 'root'");

    if (auto error = validate_command(document["root"], "root"); error)
        return error;

    for (const char* key : {"executable_path", "version", "description"}) {
        if (document.contains(key) && !document[key].is_null() &&
            !document[key].is_string()) {
            return make_error(
                ErrorCode::SchemaError,
                std::string("field '") + key + "' must be a string or null"
            );
        }
    }

    if (auto error = validate_metadata(document, "document"); error)
        return error;

    return {};
}

} // namespace wraio
