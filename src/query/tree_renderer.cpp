#include "clintrospect/query/tree_renderer.hpp"

#include "clintrospect/query/command_label.hpp"

#include <string>
#include <utility>
#include <vector>

namespace clintrospect {
namespace {

std::string join_command_path(const std::vector<std::string>& parts) {
    std::string result;

    for (const auto& part : parts) {
        if (!result.empty())
            result.push_back(' ');

        result += part;
    }

    return result;
}

} // namespace

TreeRenderer::TreeRenderer(TreeOptions options) : options_(std::move(options)) {
}

std::string TreeRenderer::label(const Command& command) const {
    CommandLabelOptions label_options;
    label_options.show_descriptions = options_.show_descriptions;
    label_options.show_option_counts = options_.show_option_counts;
    label_options.show_status = options_.show_status;
    label_options.color = options_.color;

    return command_label(command, label_options);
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
    Command copy = cli.root;

    if (!copy.command_path.empty())
        copy.name = join_command_path(copy.command_path);
    else if (copy.name.empty() && !cli.executable.empty())
        copy.name = cli.executable;

    return render(copy);
}

} // namespace clintrospect
