#include "clintrospect/discovery/exploration_policy.hpp"
#include "clintrospect/discovery/explorer.hpp"
#include "clintrospect/execution/process_runner.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/parser/generic_parser.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <string>
#include <vector>

#ifndef CLINTROSPECT_HELPER_DIR
#define CLINTROSPECT_HELPER_DIR ""
#endif

namespace {

using namespace clintrospect;

const Command* find_command(
    const std::vector<Command>& commands,
    const std::string& name
) {
    for (const auto& command : commands) {
        if (command.name == name)
            return &command;
    }

    return nullptr;
}

TEST(ExplorerIntegrationTest, ExploresFocusedCommandPath) {
    ProcessConfig config;
    config.timeout = std::chrono::milliseconds(3000);

    PosixProcessRunner runner(config);

    ExplorationPolicy policy;
    policy.max_depth = 0;
    policy.inspect_version = false;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const std::string executable =
        std::string(CLINTROSPECT_HELPER_DIR) + "/help_tree";

    const CLI cli = explorer.explore_path(executable, {"alpha"});

    EXPECT_EQ(cli.root.name, "alpha");
    EXPECT_EQ(
        cli.root.command_path,
        (std::vector<std::string>{executable, "alpha"})
    );
    ASSERT_TRUE(cli.root.explored);
    ASSERT_EQ(cli.root.sections.size(), 3U);
    EXPECT_EQ(cli.root.sections[0].title, "Usage");
    EXPECT_EQ(cli.root.sections[1].title, "Commands");
    EXPECT_EQ(cli.root.sections[2].title, "Options");

    ASSERT_EQ(cli.root.subcommands.size(), 1U);
    EXPECT_EQ(cli.root.subcommands.front().name, "nested");
    EXPECT_FALSE(cli.root.subcommands.front().explored);
}

TEST(ExplorerIntegrationTest, ExploresRealExecutableRecursively) {
    ProcessConfig config;
    config.timeout = std::chrono::milliseconds(3000);

    PosixProcessRunner runner(config);

    ExplorationPolicy policy;
    policy.max_depth = 3;
    policy.inspect_version = true;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const std::string executable =
        std::string(CLINTROSPECT_HELPER_DIR) + "/help_tree";

    const CLI cli = explorer.explore(executable);

    ASSERT_TRUE(cli.version.has_value());
    EXPECT_EQ(*cli.version, "helptree 9.9.9");

    ASSERT_TRUE(cli.root.explored);
    ASSERT_EQ(cli.root.subcommands.size(), 2U);
    ASSERT_EQ(cli.root.sections.size(), 4U);
    EXPECT_EQ(cli.root.sections[0].title, "Usage");
    EXPECT_EQ(cli.root.sections[1].title, "");
    EXPECT_EQ(cli.root.sections[2].title, "Commands");
    EXPECT_EQ(cli.root.sections[3].title, "Options");

    const auto* alpha = find_command(cli.root.subcommands, "alpha");
    ASSERT_NE(alpha, nullptr);
    EXPECT_TRUE(alpha->explored);
    ASSERT_EQ(alpha->subcommands.size(), 1U);
    ASSERT_EQ(alpha->sections.size(), 3U);
    EXPECT_EQ(alpha->sections[0].title, "Usage");
    EXPECT_EQ(alpha->sections[1].title, "Commands");
    EXPECT_EQ(alpha->sections[2].title, "Options");

    const auto* nested = find_command(alpha->subcommands, "nested");
    ASSERT_NE(nested, nullptr);
    EXPECT_TRUE(nested->explored);

    const auto* beta = find_command(cli.root.subcommands, "beta");
    ASSERT_NE(beta, nullptr);
    EXPECT_TRUE(beta->explored);
}

} // namespace
