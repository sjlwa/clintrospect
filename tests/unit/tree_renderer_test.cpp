#include "clintrospect/query/tree_renderer.hpp"

#include "clintrospect/core/types.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/option.hpp"

#include <gtest/gtest.h>

#include <string>

namespace {

using namespace clintrospect;

CLI make_tree() {
    CLI cli;
    cli.executable = "root";
    cli.root.name = "root";
    cli.root.explored = true;
    cli.root.exploration_status = ExplorationStatus::Explored;

    Command a;
    a.name = "a";
    a.description = "A command";
    a.explored = true;
    a.exploration_status = ExplorationStatus::Explored;

    Option option;
    option.long_name = "--value";
    a.options.push_back(option);

    Command a1;
    a1.name = "a1";
    a1.explored = true;
    a1.exploration_status = ExplorationStatus::Explored;
    a.subcommands.push_back(a1);

    Command a2;
    a2.name = "a2";
    a2.exploration_status = ExplorationStatus::NotExplored;
    a.subcommands.push_back(a2);

    Command b;
    b.name = "b";
    b.exploration_status = ExplorationStatus::Failed;

    cli.root.subcommands.push_back(a);
    cli.root.subcommands.push_back(b);

    return cli;
}

} // namespace

TEST(TreeRendererTest, RendersUnicodeTree) {
    const CLI cli = make_tree();

    const std::string rendered = TreeRenderer{}.render(cli);

    EXPECT_EQ(
        rendered,
        "root\n"
        "├── a\n"
        "│   ├── a1\n"
        "│   └── a2\n"
        "└── b\n"
    );
}

TEST(TreeRendererTest, RendersAsciiTree) {
    TreeOptions options;
    options.ascii = true;

    const std::string rendered = TreeRenderer{options}.render(make_tree());

    EXPECT_EQ(
        rendered,
        "root\n"
        "|-- a\n"
        "|   |-- a1\n"
        "|   `-- a2\n"
        "`-- b\n"
    );
}

TEST(TreeRendererTest, RespectsMaximumDisplayDepth) {
    TreeOptions options;
    options.max_depth = 1;

    const std::string rendered = TreeRenderer{options}.render(make_tree());

    EXPECT_EQ(rendered, "root\n├── a\n└── b\n");
}

TEST(TreeRendererTest, ShowsOptionCountsDescriptionsAndStatus) {
    TreeOptions options;
    options.show_option_counts = true;
    options.show_descriptions = true;
    options.show_status = true;

    const std::string rendered = TreeRenderer{options}.render(make_tree());

    EXPECT_NE(rendered.find("a (1 options) - A command"), std::string::npos);
    EXPECT_NE(
        rendered.find("a2 (0 options) [not explored]"),
        std::string::npos
    );
    EXPECT_NE(rendered.find("b (0 options) [failed]"), std::string::npos);
}

TEST(TreeRendererTest, FallsBackToExecutableName) {
    CLI cli;
    cli.executable = "fallback";
    cli.root.name.clear();

    EXPECT_EQ(TreeRenderer{}.render(cli), "fallback\n");
}

TEST(TreeRendererTest, UsesCommandPathForFocusedRootLabel) {
    CLI cli;
    cli.executable = "docker";
    cli.root.name = "container";
    cli.root.command_path = {"docker", "container"};

    EXPECT_EQ(TreeRenderer{}.render(cli), "docker container\n");
}
