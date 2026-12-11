#include "wraio/query/tree_renderer.hpp"

#include "wraio/core/types.hpp"

#include <string>
#include <utility>

namespace wraio {
namespace {

constexpr const char* kAnsiReset = "\033[0m";
constexpr const char* kAnsiGreen = "\033[32m";
constexpr const char* kAnsiYellow = "\033[33m";
constexpr const char* kAnsiRed = "\033[31m";

} // namespace

TreeRenderer::TreeRenderer(TreeOptions options) : options_(std::move(options)) {
}

std::string TreeRenderer::label(const Command& command) const {
    std::string result = command.name;

    if (options_.show_option_counts) {
        const std::size_t count =
            command.options.size() + command.global_options.size();
        result += " (" + std::to_string(count) + " options)";
    }

    if (options_.show_status) {
        switch (command.exploration_status) {
        case ExplorationStatus::Explored:
            break;
        case ExplorationStatus::Partial:
            result += " [partial]";
            break;
        case ExplorationStatus::Failed:
            result += " [failed]";
            break;
        case ExplorationStatus::NotExplored:
            result += " [not explored]";
            break;
        }
    }

    if (options_.show_descriptions && !command.description.empty())
        result += " - " + command.description;

    if (options_.color) {
        const char* color = kAnsiGreen;

        if (command.exploration_status == ExplorationStatus::Failed)
            color = kAnsiRed;
        else if (command.exploration_status == ExplorationStatus::Partial)
            color = kAnsiYellow;
        else if (!command.explored)
            color = kAnsiYellow;

        return std::string(color) + result + kAnsiReset;
    }

    return result;
}

void TreeRenderer::render_children(
    const Command& command,
    std::size_t depth,
    const std::string& prefix,
    std::string& output
) const {
    if (options_.max_depth != 0 && depth > options_.max_depth)
        return;

    const auto& children = command.subcommands;

    for (std::size_t i = 0; i < children.size(); ++i) {
        const bool last = i + 1 == children.size();
        const std::string connector = options_.ascii
                                          ? (last ? "`-- " : "|-- ")
                                          : (last ? "└── " : "├── ");
        const std::string next_prefix =
            prefix +
            (options_.ascii ? (last ? "    " : "|   ")
                            : (last ? "    " : "│   "));

        output += prefix;
        output += connector;
        output += label(children[i]);
        output.push_back('\n');

        render_children(children[i], depth + 1, next_prefix, output);
    }
}

std::string TreeRenderer::render(const Command& root) const {
    std::string output;
    output += label(root);
    output.push_back('\n');

    render_children(root, 1, "", output);

    return output;
}

std::string TreeRenderer::render(const CLI& cli) const {
    if (cli.root.name.empty() && !cli.executable.empty()) {
        Command copy = cli.root;
        copy.name = cli.executable;
        return render(copy);
    }

    return render(cli.root);
}

} // namespace wraio
