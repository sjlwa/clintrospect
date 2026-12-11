#pragma once

#include "wraio/core/metadata.hpp"
#include "wraio/core/types.hpp"
#include "wraio/model/argument.hpp"
#include "wraio/model/example.hpp"
#include "wraio/model/option.hpp"

#include <optional>
#include <string>
#include <vector>

namespace wraio {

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

    bool explored = false;
    bool has_help = false;
    ExplorationStatus exploration_status = ExplorationStatus::NotExplored;

    DiscoveryMetadata discovery;
};

} // namespace wraio
