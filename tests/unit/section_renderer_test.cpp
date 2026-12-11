#include "clintrospect/query/section_renderer.hpp"

#include "clintrospect/core/types.hpp"
#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/option.hpp"
#include "clintrospect/model/section.hpp"

#include <gtest/gtest.h>

#include <string>

namespace {

using namespace clintrospect;

Command make_root() {
    Command root;
    root.name = "root";
    root.command_path = {"root"};
    root.explored = true;
    root.exploration_status = ExplorationStatus::Explored;
    return root;
}

SectionEntry make_option_entry(
    const std::string& label,
    const std::string& description
) {
    SectionEntry entry;
    entry.kind = SectionEntryKind::Option;
    entry.label = label;
    entry.description = description;
    return entry;
}

SectionEntry make_command_entry(
    const std::string& label,
    const std::string& description = {}
) {
    SectionEntry entry;
    entry.kind = SectionEntryKind::Command;
    entry.label = label;
    entry.description = description;
    return entry;
}

} // namespace

TEST(SectionRendererTest, RendersAllSectionsAsHeadingBlocks) {
    Command root = make_root();

    CommandSection usage;
    usage.title = "Usage";
    usage.kind = SectionKind::Usage;

    SectionEntry usage_line;
    usage_line.kind = SectionEntryKind::Text;
    usage_line.lines = {"root [OPTIONS]"};
    usage.entries.push_back(usage_line);
    root.sections.push_back(usage);

    CommandSection options;
    options.title = "Options";
    options.kind = SectionKind::Options;
    options.entries.push_back(make_option_entry("-h, --help", "Show help"));
    root.sections.push_back(options);

    CommandSection commands;
    commands.title = "Commands";
    commands.kind = SectionKind::Commands;
    commands.entries.push_back(make_command_entry("child", "Child command"));
    root.sections.push_back(commands);

    const std::string rendered = SectionRenderer{}.render(root);

    EXPECT_EQ(
        rendered,
        "root\n"
        "\n"
        "Usage:\n"
        "  root [OPTIONS]\n"
        "\n"
        "Options:\n"
        "  -h, --help\n"
        "\n"
        "Commands:\n"
        "  child\n"
    );
}

TEST(SectionRendererTest, NestsExploredChildSectionsUnderEntry) {
    Command root = make_root();

    Command child;
    child.name = "child";
    child.command_path = {"root", "child"};
    child.explored = true;
    child.exploration_status = ExplorationStatus::Explored;

    CommandSection child_usage;
    child_usage.title = "Usage";
    child_usage.kind = SectionKind::Usage;

    SectionEntry child_usage_line;
    child_usage_line.kind = SectionEntryKind::Text;
    child_usage_line.lines = {"root child [OPTIONS]"};
    child_usage.entries.push_back(child_usage_line);
    child.sections.push_back(child_usage);

    CommandSection child_options;
    child_options.title = "Options";
    child_options.kind = SectionKind::Options;
    child_options.entries.push_back(
        make_option_entry("--flag", "Child flag")
    );
    child.sections.push_back(child_options);

    root.subcommands.push_back(child);

    CommandSection commands;
    commands.title = "Commands";
    commands.kind = SectionKind::Commands;
    commands.entries.push_back(make_command_entry("child"));
    root.sections.push_back(commands);

    const std::string rendered = SectionRenderer{}.render(root);

    EXPECT_EQ(
        rendered,
        "root\n"
        "\n"
        "Commands:\n"
        "  child\n"
        "\n"
        "    Usage:\n"
        "      root child [OPTIONS]\n"
        "\n"
        "    Options:\n"
        "      --flag\n"
    );
}

TEST(SectionRendererTest, ShowsDescriptionsAndStatusOnlyWhenEnabled) {
    Command root = make_root();

    Command child;
    child.name = "child";
    child.description = "Child command";
    child.explored = true;
    child.exploration_status = ExplorationStatus::Partial;

    CommandSection child_options;
    child_options.title = "Options";
    child_options.kind = SectionKind::Options;
    child_options.entries.push_back(
        make_option_entry("--flag", "Child flag")
    );
    child.sections.push_back(child_options);

    root.subcommands.push_back(child);

    CommandSection commands;
    commands.title = "Commands";
    commands.kind = SectionKind::Commands;
    commands.entries.push_back(make_command_entry("child"));
    root.sections.push_back(commands);

    SectionRenderOptions options;
    options.show_descriptions = true;
    options.show_status = true;

    const std::string rendered = SectionRenderer{options}.render(root);

    EXPECT_NE(
        rendered.find("  child [partial] - Child command\n"),
        std::string::npos
    );
    EXPECT_NE(rendered.find("      --flag  Child flag\n"), std::string::npos);
}

TEST(SectionRendererTest, RendersNestedSectionsOnlyOnceForDuplicateEntries) {
    Command root = make_root();

    Command child;
    child.name = "child";
    child.explored = true;
    child.exploration_status = ExplorationStatus::Explored;

    CommandSection child_commands;
    child_commands.title = "Commands";
    child_commands.kind = SectionKind::Commands;
    child_commands.entries.push_back(make_command_entry("grand"));
    child.sections.push_back(child_commands);

    root.subcommands.push_back(child);

    CommandSection first;
    first.title = "First";
    first.kind = SectionKind::Commands;
    first.entries.push_back(make_command_entry("child"));
    root.sections.push_back(first);

    CommandSection second;
    second.title = "Second";
    second.kind = SectionKind::Commands;
    second.entries.push_back(make_command_entry("child"));
    root.sections.push_back(second);

    const std::string rendered = SectionRenderer{}.render(root);

    const std::string marker = "    Commands:\n      grand\n";
    const auto first_pos = rendered.find(marker);
    ASSERT_NE(first_pos, std::string::npos);
    EXPECT_EQ(rendered.find(marker, first_pos + 1), std::string::npos);
}

TEST(SectionRendererTest, AppendsUnmatchedSubcommandsUnderCommandsFallback) {
    Command root = make_root();

    Command alpha;
    alpha.name = "alpha";
    alpha.exploration_status = ExplorationStatus::NotExplored;

    Command beta;
    beta.name = "beta";
    beta.exploration_status = ExplorationStatus::NotExplored;

    root.subcommands.push_back(alpha);
    root.subcommands.push_back(beta);

    CommandSection commands;
    commands.title = "Commands";
    commands.kind = SectionKind::Commands;
    commands.entries.push_back(make_command_entry("alpha"));
    root.sections.push_back(commands);

    const std::string rendered = SectionRenderer{}.render(root);

    EXPECT_NE(rendered.find("Commands:\n  alpha\n"), std::string::npos);
    EXPECT_NE(rendered.find("\nCommands:\n  beta\n"), std::string::npos);
}

TEST(SectionRendererTest, FallsBackToTreeWhenSectionsAreMissing) {
    Command root = make_root();

    Command child;
    child.name = "child";
    child.exploration_status = ExplorationStatus::NotExplored;
    root.subcommands.push_back(child);

    const std::string rendered = SectionRenderer{}.render(root);

    EXPECT_EQ(rendered, "root\n└── child\n");
}

TEST(SectionRendererTest, FallbackUsesFullPathForFocusedRoot) {
    Command root;
    root.name = "container";
    root.command_path = {"docker", "container"};

    EXPECT_EQ(SectionRenderer{}.render(root), "docker container\n");
}
