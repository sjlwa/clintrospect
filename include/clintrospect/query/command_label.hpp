#pragma once

#include "clintrospect/model/command.hpp"

#include <string>

namespace clintrospect {

struct CommandLabelOptions {
    bool show_descriptions = false;
    bool show_option_counts = false;
    bool show_status = false;
    bool color = false;
};

// Formats one command label for tree and section renderers.
std::string command_label(
    const Command& command,
    const CommandLabelOptions& options
);

} // namespace clintrospect
