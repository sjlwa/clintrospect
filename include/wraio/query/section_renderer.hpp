#pragma once

#include "wraio/model/cli.hpp"
#include "wraio/model/command.hpp"

#include <string>

namespace wraio {

struct SectionRenderOptions {
    bool show_descriptions = false;
    bool show_status = false;
    bool color = false;
};

// Renders commands as their original help sections, nesting explored child
// sections underneath the command entries that reference them.
class SectionRenderer {
public:
    explicit SectionRenderer(SectionRenderOptions options = {});

    std::string render(const CLI& cli) const;
    std::string render(const Command& root) const;

private:
    SectionRenderOptions options_;
};

} // namespace wraio
