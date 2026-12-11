#include "clintrospect/query/section_renderer.hpp"

#include "clintrospect/model/section.hpp"
#include "clintrospect/query/command_label.hpp"
#include "clintrospect/query/tree_renderer.hpp"

#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace clintrospect {
namespace {

std::string join_path(const std::vector<std::string>& parts) {
    std::string result;

    for (const auto& part : parts) {
        if (!result.empty())
            result.push_back(' ');

        result += part;
    }

    return result;
}

const Command* find_subcommand(
    const Command& parent,
    const std::string& name
) {
    for (const auto& child : parent.subcommands) {
        if (child.name == name)
            return &child;
    }

    return nullptr;
}

CommandLabelOptions label_options(const SectionRenderOptions& options) {
    CommandLabelOptions result;
    result.show_descriptions = options.show_descriptions;
    result.show_status = options.show_status;
    result.color = options.color;

    return result;
}

void render_body(
    const Command& command,
    const std::string& indent,
    bool leading_blank,
    const SectionRenderOptions& options,
    std::string& output
);

bool render_entry(
    const Command& parent,
    const SectionEntry& entry,
    const std::string& entry_indent,
    const std::string& child_indent,
    const SectionRenderOptions& options,
    std::set<std::string>& rendered_children,
    std::string& output
) {
    if (entry.kind == SectionEntryKind::Command) {
        const Command* child = find_subcommand(parent, entry.label);
        std::string label;

        if (child != nullptr) {
            label = command_label(*child, label_options(options));
        } else {
            label = entry.label;

            if (options.show_descriptions && !entry.description.empty())
                label += " - " + entry.description;
        }

        output += entry_indent;
        output += label;
        output.push_back('\n');

        if (child == nullptr)
            return false;

        const bool first = rendered_children.insert(child->name).second;

        if (first && child->explored && !child->sections.empty()) {
            output.push_back('\n');
            render_body(*child, child_indent, false, options, output);
            return true;
        }

        return false;
    }

    if (!entry.label.empty()) {
        output += entry_indent;
        output += entry.label;

        if (options.show_descriptions && !entry.description.empty()) {
            output += "  ";
            output += entry.description;
        }

        output.push_back('\n');
        return false;
    }

    if (!entry.description.empty()) {
        output += entry_indent;
        output += entry.description;
        output.push_back('\n');
        return false;
    }

    for (const auto& line : entry.lines) {
        output += entry_indent;
        output += line;
        output.push_back('\n');
    }

    return false;
}

void render_body(
    const Command& command,
    const std::string& indent,
    bool leading_blank,
    const SectionRenderOptions& options,
    std::string& output
) {
    std::set<std::string> rendered_children;
    bool wrote_any = false;

    for (const auto& section : command.sections) {
        const std::string entry_indent =
            section.title.empty() ? indent : indent + "  ";
        const std::string child_indent = indent + "    ";

        if (!section.title.empty()) {
            if (wrote_any || leading_blank)
                output.push_back('\n');

            output += indent;
            output += section.title;

            if (output.back() != ':')
                output.push_back(':');

            output.push_back('\n');
        }

        for (std::size_t i = 0; i < section.entries.size(); ++i) {
            const bool nested = render_entry(
                command,
                section.entries[i],
                entry_indent,
                child_indent,
                options,
                rendered_children,
                output
            );

            if (nested && i + 1 < section.entries.size())
                output.push_back('\n');
        }

        wrote_any = true;
    }

    std::vector<const Command*> unmatched;

    for (const auto& child : command.subcommands) {
        if (rendered_children.find(child.name) == rendered_children.end())
            unmatched.push_back(&child);
    }

    if (unmatched.empty())
        return;

    if (wrote_any)
        output.push_back('\n');

    output += indent + "Commands:\n";

    const std::string entry_indent = indent + "  ";
    const std::string child_indent = indent + "    ";

    for (std::size_t i = 0; i < unmatched.size(); ++i) {
        SectionEntry entry;
        entry.kind = SectionEntryKind::Command;
        entry.label = unmatched[i]->name;
        entry.description = unmatched[i]->description;

        const bool nested = render_entry(
            command,
            entry,
            entry_indent,
            child_indent,
            options,
            rendered_children,
            output
        );

        if (nested && i + 1 < unmatched.size())
            output.push_back('\n');
    }
}

} // namespace

SectionRenderer::SectionRenderer(SectionRenderOptions options)
    : options_(options) {
}

std::string SectionRenderer::render(const Command& root) const {
    if (root.sections.empty()) {
        TreeOptions tree_options;
        tree_options.show_descriptions = options_.show_descriptions;
        tree_options.show_status = options_.show_status;
        tree_options.color = options_.color;

        Command copy = root;

        if (!copy.command_path.empty())
            copy.name = join_path(copy.command_path);

        return TreeRenderer(tree_options).render(copy);
    }

    const std::vector<std::string> path =
        root.command_path.empty()
            ? std::vector<std::string>{root.name}
            : root.command_path;

    std::string output = join_path(path) + '\n';
    render_body(root, "", true, options_, output);

    return output;
}

std::string SectionRenderer::render(const CLI& cli) const {
    if (cli.root.name.empty() && !cli.executable.empty()) {
        Command copy = cli.root;
        copy.name = cli.executable;
        return render(copy);
    }

    return render(cli.root);
}

} // namespace clintrospect
