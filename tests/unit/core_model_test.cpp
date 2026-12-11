#include "clintrospect/core/metadata.hpp"
#include "clintrospect/core/types.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"

#include <gtest/gtest.h>

namespace {

using namespace clintrospect;

TEST(CoreModelTest, CommandDefaultsAreUnclassified) {
    Command command;
    command.name = "docker";

    EXPECT_FALSE(command.explored);
    EXPECT_FALSE(command.has_help);
    EXPECT_EQ(command.exploration_status, ExplorationStatus::NotExplored);
    EXPECT_EQ(command.discovery.status, DiscoveryStatus::Unavailable);
    EXPECT_EQ(command.discovery.provenance, Provenance::Unknown);
    EXPECT_TRUE(command.options.empty());
    EXPECT_TRUE(command.subcommands.empty());
    EXPECT_TRUE(command.sections.empty());
}

TEST(CoreModelTest, RecursiveCommandsAreOwnedByValue) {
    Command root;
    root.name = "docker";

    Command child;
    child.name = "container";
    child.command_path = {"docker", "container"};

    root.subcommands.push_back(child);

    ASSERT_EQ(root.subcommands.size(), 1U);
    EXPECT_EQ(root.subcommands.front().name, "container");
    EXPECT_EQ(root.subcommands.front().command_path.size(), 2U);
}

TEST(CoreModelTest, CliUsesCurrentSchemaVersion) {
    CLI cli;
    cli.executable = "git";

    EXPECT_EQ(cli.schema_version, kSchemaVersion);
    EXPECT_FALSE(cli.version.has_value());
    EXPECT_FALSE(cli.executable_path.has_value());
}

TEST(CoreModelTest, OptionScopeAndValueTypeDefaults) {
    Option option;
    option.long_name = "--verbose";

    EXPECT_FALSE(option.takes_value);
    EXPECT_EQ(option.scope, OptionScope::Local);
    EXPECT_EQ(option.value_type, ValueType::Unknown);
    EXPECT_FALSE(option.default_value.has_value());
}

} // namespace
