#pragma once

#include "clintrospect/core/metadata.hpp"
#include "clintrospect/model/command.hpp"

#include <optional>
#include <string>

namespace clintrospect {

// The normalized, framework-independent description of one CLI application.
struct CLI {
    std::string executable;
    std::optional<std::string> executable_path;
    std::optional<std::string> version;
    std::string description;

    Command root;

    int schema_version = kSchemaVersion;
    DiscoveryMetadata discovery;
};

} // namespace clintrospect
