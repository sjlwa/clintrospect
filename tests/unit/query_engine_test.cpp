#include "clintrospect/query/query_engine.hpp"

#include "clintrospect/core/errors.hpp"
#include "clintrospect/core/types.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/option.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {

using namespace clintrospect;

CLI make_cli() {
    CLI cli;
    cli.executable = "docker";
    cli.root.name = "docker";
    cli.root.command_path = {"docker"};

    Option global_config;
    global_config.long_name = "--config";
    global_config.takes_value = true;
    global_config.scope = OptionScope::Global;
    cli.root.global_options.push_back(global_config);

    Command container;
    container.name = "container";
    container.command_path = {"docker", "container"};

    Option all;
    all.short_name = "-a";
    all.long_name = "--all";
    container.options.push_back(all);

    Command ls;
    ls.name = "ls";
    ls.command_path = {"docker", "container", "ls"};

    Option format;
    format.short_name = "-f";
    format.long_name = "--format";
    format.takes_value = true;
    ls.options.push_back(format);

    container.subcommands.push_back(ls);

    Command inspect;
    inspect.name = "inspect";
    inspect.command_path = {"docker", "container", "inspect"};
    container.subcommands.push_back(inspect);

    cli.root.subcommands.push_back(container);

    Command image;
    image.name = "image";
    image.command_path = {"docker", "image"};

    Option image_all;
    image_all.long_name = "--all";
    image.options.push_back(image_all);

    cli.root.subcommands.push_back(image);

    return cli;
}

} // namespace

TEST(QueryEngineTest, FindsCommandsWithOrWithoutExecutablePrefix) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto with_prefix =
        query.find_command({"docker", "container", "ls"});
    ASSERT_TRUE(with_prefix.ok()) << with_prefix.error.message;
    EXPECT_EQ(with_prefix.value->name, "ls");

    const auto without_prefix = query.find_command({"container"});
    ASSERT_TRUE(without_prefix.ok());
    EXPECT_EQ(without_prefix.value->name, "container");

    const auto root = query.find_command({});
    ASSERT_TRUE(root.ok());
    EXPECT_EQ(root.value->name, "docker");
}

TEST(QueryEngineTest, ReportsMissingCommand) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto missing = query.find_command({"container", "missing"});

    EXPECT_FALSE(missing.ok());
    EXPECT_EQ(missing.error.code, ErrorCode::NotFound);
    EXPECT_NE(missing.error.message.find("missing"), std::string::npos);
}

TEST(QueryEngineTest, FindsCommandByBareName) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const Command* found = query.find_command_by_name("inspect");
    ASSERT_NE(found, nullptr);
    EXPECT_EQ(found->name, "inspect");
    EXPECT_EQ(found->command_path.size(), 3U);
}

TEST(QueryEngineTest, FindsOptionsByLongAndShortName) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto by_long =
        query.find_option({"docker", "container", "ls"}, "--format");
    ASSERT_TRUE(by_long.has_value());
    EXPECT_EQ(*((*by_long)->long_name), "--format");

    const auto by_short =
        query.find_option({"docker", "container", "ls"}, "-f");
    ASSERT_TRUE(by_short.has_value());
    EXPECT_EQ(*((*by_short)->short_name), "-f");

    EXPECT_FALSE(
        query.find_option({"docker", "container", "ls"}, "--nope").has_value()
    );
}

TEST(QueryEngineTest, SearchesCommandsBySubstringAndPrefix) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto substring = query.search_commands("con");
    ASSERT_EQ(substring.size(), 1U);
    EXPECT_EQ(substring.front().command->name, "container");

    const auto prefix = query.search_commands("co", true);
    ASSERT_EQ(prefix.size(), 1U);
    EXPECT_EQ(prefix.front().command->name, "container");

    const auto no_prefix = query.search_commands("on", true);
    EXPECT_TRUE(no_prefix.empty());

    const auto case_insensitive = query.search_commands("INSPECT");
    ASSERT_EQ(case_insensitive.size(), 1U);
}

TEST(QueryEngineTest, SearchesOptionsAcrossCommands) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto all = query.search_options("all");
    ASSERT_EQ(all.size(), 2U);

    const auto formatted = query.search_options("--f", true);
    ASSERT_EQ(formatted.size(), 1U);
    EXPECT_TRUE(formatted.front().option->long_name.has_value());
    EXPECT_EQ(*formatted.front().option->long_name, "--format");
}

TEST(QueryEngineTest, ReturnsSubcommandsAndPaths) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto subcommands = query.get_subcommands({"docker", "container"});
    ASSERT_TRUE(subcommands.ok());
    ASSERT_EQ(subcommands.value.size(), 2U);
    EXPECT_EQ(subcommands.value.front()->name, "ls");
    EXPECT_EQ(subcommands.value.back()->name, "inspect");

    const auto path = query.get_command_path({"docker", "container", "ls"});
    ASSERT_TRUE(path.ok());
    ASSERT_EQ(path.value.size(), 3U);
    EXPECT_EQ(path.value[0], "docker");
    EXPECT_EQ(path.value[1], "container");
    EXPECT_EQ(path.value[2], "ls");
}

TEST(QueryEngineTest, ReturnsGlobalOptions) {
    const CLI cli = make_cli();
    const QueryEngine query(cli);

    const auto globals = query.get_global_options();
    ASSERT_EQ(globals.size(), 1U);
    EXPECT_EQ(*globals.front().option->long_name, "--config");
    EXPECT_TRUE(globals.front().global);
}
