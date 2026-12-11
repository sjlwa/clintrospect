#include "clintrospect/storage/schema_validator.hpp"

#include "clintrospect/core/metadata.hpp"

#include <string>

namespace clintrospect {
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

Error validate_sections(const json& command, const std::string& where) {
    if (!command.contains("sections") || command["sections"].is_null())
        return {};

    if (!command["sections"].is_array())
        return make_error(
            ErrorCode::SchemaError,
            where + ": field 'sections' must be an array"
        );

    std::size_t section_index = 0;

    for (const auto& section : command["sections"]) {
        const std::string section_where =
            where + ".sections[" + std::to_string(section_index) + "]";

        if (!section.is_object())
            return make_error(
                ErrorCode::SchemaError,
                section_where + ": section must be an object"
            );

        if (auto error = validate_string(section, "title", section_where);
            error) {
            return error;
        }

        if (auto error = validate_string(section, "kind", section_where);
            error) {
            return error;
        }

        if (section.contains("entries") && !section["entries"].is_null()) {
            if (!section["entries"].is_array())
                return make_error(
                    ErrorCode::SchemaError,
                    section_where + ": field 'entries' must be an array"
                );

            std::size_t entry_index = 0;

            for (const auto& entry : section["entries"]) {
                const std::string entry_where =
                    section_where + ".entries[" +
                    std::to_string(entry_index) + "]";

                if (!entry.is_object())
                    return make_error(
                        ErrorCode::SchemaError,
                        entry_where + ": entry must be an object"
                    );

                if (auto error =
                        validate_string(entry, "kind", entry_where);
                    error) {
                    return error;
                }

                if (auto error =
                        validate_string(entry, "label", entry_where);
                    error) {
                    return error;
                }

                if (auto error =
                        validate_string(entry, "description", entry_where);
                    error) {
                    return error;
                }

                if (entry.contains("global") && !entry["global"].is_null() &&
                    !entry["global"].is_boolean()) {
                    return make_error(
                        ErrorCode::SchemaError,
                        entry_where + ": field 'global' must be a boolean"
                    );
                }

                if (entry.contains("lines") && !entry["lines"].is_null()) {
                    if (!entry["lines"].is_array())
                        return make_error(
                            ErrorCode::SchemaError,
                            entry_where + ": field 'lines' must be an array"
                        );

                    for (const auto& line : entry["lines"]) {
                        if (!line.is_string())
                            return make_error(
                                ErrorCode::SchemaError,
                                entry_where +
                                    ": field 'lines' must contain strings"
                            );
                    }
                }

                ++entry_index;
            }
        }

        ++section_index;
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

    if (auto error = validate_sections(command, where); error)
        return error;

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

} // namespace clintrospect
