#pragma once

#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"

#include <cstddef>
#include <string>

namespace clintrospect {

struct TreeOptions {
    bool ascii = false;

    // 0 means unlimited.
    std::size_t max_depth = 0;

    bool show_descriptions = false;
    bool show_option_counts = false;
    bool show_status = false;
    bool color = false;
};

// Renders a command hierarchy as a terminal tree.
class TreeRenderer {
public:
    explicit TreeRenderer(TreeOptions options = {});

    std::string render(const CLI& cli) const;
    std::string render(const Command& root) const;

private:
    void render_children(
        const Command& command,
        std::size_t depth,
        const std::string& prefix,
        std::string& output
    ) const;

    std::string label(const Command& command) const;

    TreeOptions options_;
};

} // namespace clintrospect
