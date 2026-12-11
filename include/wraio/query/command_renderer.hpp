#pragma once

#include "wraio/model/command.hpp"

#include <string>

namespace wraio {

// Renders a command using the original help section headings when present.
// The normalized fields are used as a fallback for older or inferred models.
class CommandRenderer {
public:
    std::string render(const Command& command) const;
    std::string render_options(const Command& command) const;
};

} // namespace wraio
