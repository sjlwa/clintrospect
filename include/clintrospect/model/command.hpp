#pragma once

#include "clintrospect/core/metadata.hpp"
#include "clintrospect/core/types.hpp"
#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/example.hpp"
#include "clintrospect/model/option.hpp"
#include "clintrospect/model/section.hpp"

#include <optional>
#include <string>
#include <vector>

namespace clintrospect {

// A node in the command hierarchy. Subcommands are owned by value, giving the
// model a natural recursive shape without raw or shared pointers.
struct Command {
    std::string name;
    std::string description;
    std::optional<std::string> usage;

    // Full path from the executable root, e.g. {"docker", "container", "ls"}.
    std::vector<std::string> command_path;

    std::vector<Option> options;
    std::vector<Option> global_options;
    std::vector<Argument> arguments;
    std::vector<Command> subcommands;
    std::vector<Example> examples;

    // The help output organized by its original section headings. This is the
    // presentation layer; the normalized fields above remain authoritative for
    // querying and tree/search operations.
    std::vector<CommandSection> sections;

    bool explored = false;
    bool has_help = false;
    ExplorationStatus exploration_status = ExplorationStatus::NotExplored;

    DiscoveryMetadata discovery;
};

} // namespace clintrospect
