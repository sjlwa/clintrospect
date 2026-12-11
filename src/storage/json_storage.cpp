#include "clintrospect/storage/json_storage.hpp"

#include "clintrospect/core/metadata.hpp"
#include "clintrospect/core/types.hpp"
#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/example.hpp"
#include "clintrospect/model/option.hpp"
#include "clintrospect/storage/schema_validator.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <unistd.h>
#include <utility>
#include <vector>

namespace clintrospect {
namespace {

using nlohmann::json;

const char* to_string(ValueType value) {
    switch (value) {
    case ValueType::String:
        return "String";
    case ValueType::Integer:
        return "Integer";
    case ValueType::Boolean:
        return "Boolean";
    case ValueType::Choice:
        return "Choice";
    case ValueType::Path:
        return "Path";
    case ValueType::Unknown:
    default:
        return "Unknown";
    }
}

const char* to_string(DiscoveryStatus value) {
    switch (value) {
    case DiscoveryStatus::Discovered:
        return "Discovered";
    case DiscoveryStatus::Inferred:
        return "Inferred";
    case DiscoveryStatus::Unsupported:
        return "Unsupported";
    case DiscoveryStatus::Failed:
        return "Failed";
    case DiscoveryStatus::Unavailable:
    default:
        return "Unavailable";
    }
}

const char* to_string(Provenance value) {
    switch (value) {
    case Provenance::Help:
        return "Help";
    case Provenance::StaticProbe:
        return "StaticProbe";
    case Provenance::Dynamic:
        return "Dynamic";
    case Provenance::Adapter:
        return "Adapter";
    case Provenance::Inference:
        return "Inference";
    case Provenance::Unknown:
    default:
        return "Unknown";
    }
}

const char* to_string(OptionScope value) {
    return value == OptionScope::Global ? "Global" : "Local";
}

const char* to_string(ExplorationStatus value) {
    switch (value) {
    case ExplorationStatus::Explored:
        return "Explored";
    case ExplorationStatus::Partial:
        return "Partial";
    case ExplorationStatus::Failed:
        return "Failed";
    case ExplorationStatus::NotExplored:
    default:
        return "NotExplored";
    }
}

const char* to_string(SectionKind value) {
    switch (value) {
    case SectionKind::Usage:
        return "Usage";
    case SectionKind::Description:
        return "Description";
    case SectionKind::Context:
        return "Context";
    case SectionKind::Commands:
        return "Commands";
    case SectionKind::Options:
        return "Options";
    case SectionKind::Arguments:
        return "Arguments";
    case SectionKind::Examples:
        return "Examples";
    case SectionKind::EnvironmentVariables:
        return "EnvironmentVariables";
    case SectionKind::Other:
        return "Other";
    case SectionKind::Unknown:
    default:
        return "Unknown";
    }
}

const char* to_string(SectionEntryKind value) {
    switch (value) {
    case SectionEntryKind::Command:
        return "Command";
    case SectionEntryKind::Option:
        return "Option";
    case SectionEntryKind::Argument:
        return "Argument";
    case SectionEntryKind::Example:
        return "Example";
    case SectionEntryKind::EnvironmentVariable:
        return "EnvironmentVariable";
    case SectionEntryKind::Text:
    default:
        return "Text";
    }
}

SectionKind section_kind_from_string(const std::string& value) {
    if (value == "Usage")
        return SectionKind::Usage;
    if (value == "Description")
        return SectionKind::Description;
    if (value == "Context")
        return SectionKind::Context;
    if (value == "Commands")
        return SectionKind::Commands;
    if (value == "Options")
        return SectionKind::Options;
    if (value == "Arguments")
        return SectionKind::Arguments;
    if (value == "Examples")
        return SectionKind::Examples;
    if (value == "EnvironmentVariables")
        return SectionKind::EnvironmentVariables;
    if (value == "Other")
        return SectionKind::Other;

    return SectionKind::Unknown;
}

SectionEntryKind section_entry_kind_from_string(const std::string& value) {
    if (value == "Command")
        return SectionEntryKind::Command;
    if (value == "Option")
        return SectionEntryKind::Option;
    if (value == "Argument")
        return SectionEntryKind::Argument;
    if (value == "Example")
        return SectionEntryKind::Example;
    if (value == "EnvironmentVariable")
        return SectionEntryKind::EnvironmentVariable;

    return SectionEntryKind::Text;
}

ValueType value_type_from_string(const std::string& value) {
    if (value == "String")
        return ValueType::String;
    if (value == "Integer")
        return ValueType::Integer;
    if (value == "Boolean")
        return ValueType::Boolean;
    if (value == "Choice")
        return ValueType::Choice;
    if (value == "Path")
        return ValueType::Path;

    return ValueType::Unknown;
}

DiscoveryStatus discovery_status_from_string(const std::string& value) {
    if (value == "Discovered")
        return DiscoveryStatus::Discovered;
    if (value == "Inferred")
        return DiscoveryStatus::Inferred;
    if (value == "Unsupported")
        return DiscoveryStatus::Unsupported;
    if (value == "Failed")
        return DiscoveryStatus::Failed;

    return DiscoveryStatus::Unavailable;
}

Provenance provenance_from_string(const std::string& value) {
    if (value == "Help")
        return Provenance::Help;
    if (value == "StaticProbe")
        return Provenance::StaticProbe;
    if (value == "Dynamic")
        return Provenance::Dynamic;
    if (value == "Adapter")
        return Provenance::Adapter;
    if (value == "Inference")
        return Provenance::Inference;

    return Provenance::Unknown;
}

OptionScope option_scope_from_string(const std::string& value) {
    return value == "Global" ? OptionScope::Global : OptionScope::Local;
}

ExplorationStatus exploration_status_from_string(const std::string& value) {
    if (value == "Explored")
        return ExplorationStatus::Explored;
    if (value == "Partial")
        return ExplorationStatus::Partial;
    if (value == "Failed")
        return ExplorationStatus::Failed;

    return ExplorationStatus::NotExplored;
}

json optional_to_json(const std::optional<std::string>& value) {
    return value.has_value() ? json(*value) : json(nullptr);
}

std::optional<std::string> optional_string_from(
    const json& object,
    const char* key
) {
    if (!object.is_object() || !object.contains(key) || object[key].is_null())
        return std::nullopt;

    if (!object[key].is_string())
        return std::nullopt;

    return object[key].get<std::string>();
}

std::string string_or(const json& object, const char* key, std::string fallback = {}) {
    const auto value = optional_string_from(object, key);
    return value.has_value() ? *value : fallback;
}

bool bool_or(const json& object, const char* key, bool fallback) {
    if (!object.is_object() || !object.contains(key) ||
        !object[key].is_boolean()) {
        return fallback;
    }

    return object[key].get<bool>();
}

std::size_t size_or(const json& object, const char* key, std::size_t fallback) {
    if (!object.is_object() || !object.contains(key) ||
        !object[key].is_number_unsigned()) {
        return fallback;
    }

    return object[key].get<std::size_t>();
}

std::vector<std::string> string_array_from(const json& object, const char* key) {
    std::vector<std::string> values;

    if (!object.is_object() || !object.contains(key) ||
        !object[key].is_array()) {
        return values;
    }

    for (const auto& item : object[key]) {
        if (item.is_string())
            values.push_back(item.get<std::string>());
    }

    return values;
}

json metadata_to_json(const DiscoveryMetadata& metadata) {
    return json{
        {"status", to_string(metadata.status)},
        {"provenance", to_string(metadata.provenance)},
        {"confidence", metadata.confidence},
        {"source", optional_to_json(metadata.source)},
        {"diagnostics", metadata.diagnostics},
    };
}

DiscoveryMetadata metadata_from_json(const json& object) {
    DiscoveryMetadata metadata;

    if (!object.is_object())
        return metadata;

    metadata.status = discovery_status_from_string(string_or(object, "status"));
    metadata.provenance =
        provenance_from_string(string_or(object, "provenance"));
    metadata.confidence =
        object.contains("confidence") && object["confidence"].is_number()
            ? object["confidence"].get<double>()
            : 0.0;
    metadata.source = optional_string_from(object, "source");
    metadata.diagnostics = string_array_from(object, "diagnostics");

    return metadata;
}

json option_to_json(const Option& option) {
    return json{
        {"short_name", optional_to_json(option.short_name)},
        {"long_name", optional_to_json(option.long_name)},
        {"description", option.description},
        {"value_name", optional_to_json(option.value_name)},
        {"value_type", to_string(option.value_type)},
        {"required", option.required},
        {"takes_value", option.takes_value},
        {"repeatable", option.repeatable},
        {"choices", option.choices},
        {"default_value", optional_to_json(option.default_value)},
        {"scope", to_string(option.scope)},
    };
}

Option option_from_json(const json& object) {
    Option option;

    option.short_name = optional_string_from(object, "short_name");
    option.long_name = optional_string_from(object, "long_name");
    option.description = string_or(object, "description");
    option.value_name = optional_string_from(object, "value_name");
    option.value_type =
        value_type_from_string(string_or(object, "value_type", "Unknown"));
    option.required = bool_or(object, "required", false);
    option.takes_value = bool_or(object, "takes_value", false);
    option.repeatable = bool_or(object, "repeatable", false);
    option.choices = string_array_from(object, "choices");
    option.default_value = optional_string_from(object, "default_value");
    option.scope = option_scope_from_string(string_or(object, "scope", "Local"));

    return option;
}

json argument_to_json(const Argument& argument) {
    return json{
        {"name", argument.name},
        {"description", argument.description},
        {"required", argument.required},
        {"variadic", argument.variadic},
        {"value_type", to_string(argument.value_type)},
        {"choices", argument.choices},
        {"default_value", optional_to_json(argument.default_value)},
        {"positional_index", argument.positional_index},
    };
}

Argument argument_from_json(const json& object) {
    Argument argument;

    argument.name = string_or(object, "name");
    argument.description = string_or(object, "description");
    argument.required = bool_or(object, "required", false);
    argument.variadic = bool_or(object, "variadic", false);
    argument.value_type =
        value_type_from_string(string_or(object, "value_type", "Unknown"));
    argument.choices = string_array_from(object, "choices");
    argument.default_value = optional_string_from(object, "default_value");
    argument.positional_index = size_or(object, "positional_index", 0);

    return argument;
}

json example_to_json(const Example& example) {
    return json{
        {"command", example.command},
        {"description", example.description},
        {"source", optional_to_json(example.source)},
    };
}

Example example_from_json(const json& object) {
    Example example;

    example.command = string_or(object, "command");
    example.description = string_or(object, "description");
    example.source = optional_string_from(object, "source");

    return example;
}

json section_entry_to_json(const SectionEntry& entry) {
    return json{
        {"kind", to_string(entry.kind)},
        {"label", entry.label},
        {"description", entry.description},
        {"global", entry.global},
        {"lines", entry.lines},
    };
}

SectionEntry section_entry_from_json(const json& object) {
    SectionEntry entry;

    entry.kind =
        section_entry_kind_from_string(string_or(object, "kind", "Text"));
    entry.label = string_or(object, "label");
    entry.description = string_or(object, "description");
    entry.global = bool_or(object, "global", false);
    entry.lines = string_array_from(object, "lines");

    return entry;
}

json section_to_json(const CommandSection& section) {
    json entries = json::array();

    for (const auto& entry : section.entries)
        entries.push_back(section_entry_to_json(entry));

    return json{
        {"title", section.title},
        {"kind", to_string(section.kind)},
        {"entries", std::move(entries)},
    };
}

CommandSection section_from_json(const json& object) {
    CommandSection section;

    section.title = string_or(object, "title");
    section.kind = section_kind_from_string(string_or(object, "kind", "Unknown"));

    if (object.contains("entries") && object["entries"].is_array()) {
        for (const auto& item : object["entries"])
            section.entries.push_back(section_entry_from_json(item));
    }

    return section;
}

json command_to_json(const Command& command) {
    json options = json::array();
    json global_options = json::array();
    json arguments = json::array();
    json subcommands = json::array();
    json examples = json::array();
    json sections = json::array();

    for (const auto& option : command.options)
        options.push_back(option_to_json(option));

    for (const auto& option : command.global_options)
        global_options.push_back(option_to_json(option));

    for (const auto& argument : command.arguments)
        arguments.push_back(argument_to_json(argument));

    for (const auto& child : command.subcommands)
        subcommands.push_back(command_to_json(child));

    for (const auto& example : command.examples)
        examples.push_back(example_to_json(example));

    for (const auto& section : command.sections)
        sections.push_back(section_to_json(section));

    return json{
        {"name", command.name},
        {"description", command.description},
        {"usage", optional_to_json(command.usage)},
        {"command_path", command.command_path},
        {"options", std::move(options)},
        {"global_options", std::move(global_options)},
        {"arguments", std::move(arguments)},
        {"subcommands", std::move(subcommands)},
        {"examples", std::move(examples)},
        {"sections", std::move(sections)},
        {"explored", command.explored},
        {"has_help", command.has_help},
        {"exploration_status", to_string(command.exploration_status)},
        {"discovery", metadata_to_json(command.discovery)},
    };
}

Command command_from_json(const json& object) {
    Command command;

    command.name = string_or(object, "name");
    command.description = string_or(object, "description");
    command.usage = optional_string_from(object, "usage");
    command.command_path = string_array_from(object, "command_path");

    if (object.contains("options") && object["options"].is_array()) {
        for (const auto& item : object["options"])
            command.options.push_back(option_from_json(item));
    }

    if (object.contains("global_options") && object["global_options"].is_array()) {
        for (const auto& item : object["global_options"])
            command.global_options.push_back(option_from_json(item));
    }

    if (object.contains("arguments") && object["arguments"].is_array()) {
        for (const auto& item : object["arguments"])
            command.arguments.push_back(argument_from_json(item));
    }

    if (object.contains("examples") && object["examples"].is_array()) {
        for (const auto& item : object["examples"])
            command.examples.push_back(example_from_json(item));
    }

    if (object.contains("sections") && object["sections"].is_array()) {
        for (const auto& item : object["sections"])
            command.sections.push_back(section_from_json(item));
    }

    // Accept the older "commands" key for backward compatibility.
    const json* children = nullptr;

    if (object.contains("subcommands") && object["subcommands"].is_array())
        children = &object["subcommands"];
    else if (object.contains("commands") && object["commands"].is_array())
        children = &object["commands"];

    if (children != nullptr) {
        for (const auto& item : *children)
            command.subcommands.push_back(command_from_json(item));
    }

    command.explored = bool_or(object, "explored", false);
    command.has_help = bool_or(object, "has_help", false);
    command.exploration_status = exploration_status_from_string(
        string_or(object, "exploration_status", "NotExplored")
    );

    if (object.contains("discovery"))
        command.discovery = metadata_from_json(object["discovery"]);

    return command;
}

json cli_to_json(const CLI& cli) {
    return json{
        {"schema_version", cli.schema_version},
        {"executable", cli.executable},
        {"executable_path", optional_to_json(cli.executable_path)},
        {"version", optional_to_json(cli.version)},
        {"description", cli.description},
        {"discovery", metadata_to_json(cli.discovery)},
        {"root", command_to_json(cli.root)},
    };
}

CLI cli_from_json(const json& document) {
    CLI cli;

    cli.schema_version = document.value("schema_version", kSchemaVersion);
    cli.executable = string_or(document, "executable");
    cli.executable_path = optional_string_from(document, "executable_path");
    cli.version = optional_string_from(document, "version");
    cli.description = string_or(document, "description");

    if (document.contains("discovery"))
        cli.discovery = metadata_from_json(document["discovery"]);

    if (document.contains("root"))
        cli.root = command_from_json(document["root"]);

    return cli;
}

Error atomic_write(const std::string& path, const std::string& contents) {
    const std::string temporary =
        path + ".tmp." + std::to_string(static_cast<long>(::getpid()));

    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);

        if (!file) {
            return make_error(
                ErrorCode::IoError,
                "cannot open temporary file: " + temporary
            );
        }

        file.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        file.flush();

        if (!file) {
            file.close();
            std::remove(temporary.c_str());

            return make_error(
                ErrorCode::IoError,
                "failed writing temporary file: " + temporary
            );
        }
    }

    if (std::rename(temporary.c_str(), path.c_str()) != 0) {
        const std::string message = std::strerror(errno);
        std::remove(temporary.c_str());

        return make_error(
            ErrorCode::IoError,
            "cannot replace '" + path + "': " + message
        );
    }

    return {};
}

void merge_metadata(DiscoveryMetadata& base, const DiscoveryMetadata& incoming) {
    if (incoming.status != DiscoveryStatus::Unavailable)
        base.status = incoming.status;

    if (incoming.provenance != Provenance::Unknown)
        base.provenance = incoming.provenance;

    if (incoming.confidence > base.confidence)
        base.confidence = incoming.confidence;

    if (incoming.source.has_value())
        base.source = incoming.source;

    for (const auto& diagnostic : incoming.diagnostics) {
        if (std::find(
                base.diagnostics.begin(),
                base.diagnostics.end(),
                diagnostic
            ) == base.diagnostics.end()) {
            base.diagnostics.push_back(diagnostic);
        }
    }
}

Command merge_command(const Command& base, const Command& incoming) {
    Command merged = base;

    if (!incoming.name.empty())
        merged.name = incoming.name;

    if (!incoming.description.empty())
        merged.description = incoming.description;

    if (incoming.usage.has_value())
        merged.usage = incoming.usage;

    if (!incoming.command_path.empty())
        merged.command_path = incoming.command_path;

    if (!incoming.options.empty())
        merged.options = incoming.options;

    if (!incoming.global_options.empty())
        merged.global_options = incoming.global_options;

    if (!incoming.arguments.empty())
        merged.arguments = incoming.arguments;

    if (!incoming.examples.empty())
        merged.examples = incoming.examples;

    if (!incoming.sections.empty())
        merged.sections = incoming.sections;

    if (incoming.explored)
        merged.explored = true;

    if (incoming.has_help)
        merged.has_help = true;

    if (incoming.exploration_status != ExplorationStatus::NotExplored)
        merged.exploration_status = incoming.exploration_status;

    merge_metadata(merged.discovery, incoming.discovery);

    for (const auto& child : incoming.subcommands) {
        const auto existing = std::find_if(
            merged.subcommands.begin(),
            merged.subcommands.end(),
            [&](const Command& command) { return command.name == child.name; }
        );

        if (existing == merged.subcommands.end())
            merged.subcommands.push_back(child);
        else
            *existing = merge_command(*existing, child);
    }

    return merged;
}

CLI merge_cli(const CLI& base, const CLI& incoming) {
    CLI merged = base;

    if (!incoming.executable.empty())
        merged.executable = incoming.executable;

    if (incoming.executable_path.has_value())
        merged.executable_path = incoming.executable_path;

    if (incoming.version.has_value())
        merged.version = incoming.version;

    if (!incoming.description.empty())
        merged.description = incoming.description;

    merged.schema_version = kSchemaVersion;
    merge_metadata(merged.discovery, incoming.discovery);
    merged.root = merge_command(base.root, incoming.root);

    return merged;
}

} // namespace

Error JsonStorage::save(const CLI& cli, const std::string& path) const {
    const json document = cli_to_json(cli);

    if (auto error = SchemaValidator::validate(document); error)
        return error;

    return atomic_write(path, document.dump(2) + "\n");
}

Result<CLI> JsonStorage::load(const std::string& path) const {
    Result<CLI> result;

    std::ifstream file(path, std::ios::binary);

    if (!file) {
        result.error = make_error(
            ErrorCode::IoError,
            "cannot open JSON file: " + path
        );
        return result;
    }

    const std::string contents(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );

    json document = json::parse(contents, nullptr, false);

    if (document.is_discarded()) {
        result.error = make_error(
            ErrorCode::SchemaError,
            "malformed JSON in: " + path
        );
        return result;
    }

    if (auto error = SchemaValidator::validate(document); error) {
        result.error = error;
        return result;
    }

    try {
        result.value = cli_from_json(document);
    } catch (const std::exception& exception) {
        result.error = make_error(
            ErrorCode::SchemaError,
            std::string("failed to load JSON: ") + exception.what()
        );
    }

    return result;
}

Error JsonStorage::validate(const std::string& path) const {
    std::ifstream file(path, std::ios::binary);

    if (!file)
        return make_error(ErrorCode::IoError, "cannot open JSON file: " + path);

    const std::string contents(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>()
    );

    json document = json::parse(contents, nullptr, false);

    if (document.is_discarded())
        return make_error(
            ErrorCode::SchemaError,
            "malformed JSON in: " + path
        );

    return SchemaValidator::validate(document);
}

Error JsonStorage::update(const CLI& cli, const std::string& path) const {
    std::ifstream existing(path);

    if (!existing.good())
        return save(cli, path);

    const auto loaded = load(path);

    if (!loaded.ok())
        return loaded.error;

    return save(merge_cli(loaded.value, cli), path);
}

} // namespace clintrospect
