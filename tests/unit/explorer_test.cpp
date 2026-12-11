#include "clintrospect/discovery/exploration_context.hpp"
#include "clintrospect/discovery/exploration_policy.hpp"
#include "clintrospect/discovery/explorer.hpp"
#include "clintrospect/execution/process_runner.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/parser/generic_parser.hpp"

#include <gtest/gtest.h>

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace {

using namespace clintrospect;

const char* kRootHelp =
    "Usage: prog [OPTIONS] COMMAND\n"
    "\n"
    "Commands:\n"
    "  alpha   Alpha command\n"
    "  beta    Beta command\n"
    "\n"
    "Options:\n"
    "  -h, --help   Show help\n";

const char* kAlphaHelp =
    "Usage: prog alpha [OPTIONS] COMMAND\n"
    "\n"
    "Commands:\n"
    "  one   First command\n"
    "  two   Second command\n"
    "\n"
    "Options:\n"
    "  -h, --help   Show help\n";

const char* kBetaHelp =
    "Usage: prog beta [OPTIONS]\n"
    "\n"
    "Options:\n"
    "  --flag   A flag\n";

const char* kOneHelp =
    "Usage: prog alpha one [OPTIONS]\n"
    "\n"
    "Options:\n"
    "  --x   X option\n";

const char* kTwoHelp =
    "Usage: prog alpha two [OPTIONS]\n"
    "\n"
    "Options:\n"
    "  --y   Y option\n";

class FakeProcessRunner : public ProcessRunner {
public:
    std::map<std::string, ProcessResult> responses;
    std::vector<std::string> calls;
    std::function<void(const std::string&)> on_run;

    static std::string key(
        const std::string& executable,
        const std::vector<std::string>& arguments
    ) {
        std::string key = executable;

        for (const auto& argument : arguments) {
            key.push_back(' ');
            key += argument;
        }

        return key;
    }

    ProcessResult run(
        const std::string& executable,
        const std::vector<std::string>& arguments
    ) override {
        const std::string request = key(executable, arguments);
        calls.push_back(request);

        if (on_run)
            on_run(request);

        const auto it = responses.find(request);

        if (it == responses.end()) {
            ProcessResult result;
            result.spawn_error = true;
            result.error_message = "unexpected request: " + request;
            return result;
        }

        return it->second;
    }
};

void add_help(
    FakeProcessRunner& runner,
    const std::string& request,
    const std::string& text
) {
    ProcessResult result;
    result.exit_code = 0;
    result.stdout_data = text;
    runner.responses[request] = std::move(result);
}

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

ExplorationPolicy test_policy() {
    ExplorationPolicy policy;
    policy.max_depth = 5;
    policy.inspect_version = false;

    return policy;
}

} // namespace

TEST(ExplorerTest, ExploresHierarchyRecursively) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", kRootHelp);
    add_help(runner, "prog alpha --help", kAlphaHelp);
    add_help(runner, "prog beta --help", kBetaHelp);
    add_help(runner, "prog alpha one --help", kOneHelp);
    add_help(runner, "prog alpha two --help", kTwoHelp);

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, test_policy());

    const CLI cli = explorer.explore("prog");

    ASSERT_TRUE(cli.root.explored);
    EXPECT_EQ(cli.root.exploration_status, ExplorationStatus::Explored);
    ASSERT_EQ(cli.root.subcommands.size(), 2U);

    const auto* alpha = find_command(cli.root.subcommands, "alpha");
    ASSERT_NE(alpha, nullptr);
    EXPECT_TRUE(alpha->explored);
    ASSERT_EQ(alpha->subcommands.size(), 2U);

    const auto* one = find_command(alpha->subcommands, "one");
    ASSERT_NE(one, nullptr);
    EXPECT_TRUE(one->explored);

    const auto* two = find_command(alpha->subcommands, "two");
    ASSERT_NE(two, nullptr);
    EXPECT_TRUE(two->explored);

    const auto* beta = find_command(cli.root.subcommands, "beta");
    ASSERT_NE(beta, nullptr);
    EXPECT_TRUE(beta->explored);
}

TEST(ExplorerTest, RespectsMaximumDepth) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", kRootHelp);
    add_help(runner, "prog alpha --help", kAlphaHelp);
    add_help(runner, "prog beta --help", kBetaHelp);
    add_help(runner, "prog alpha one --help", kOneHelp);
    add_help(runner, "prog alpha two --help", kTwoHelp);

    auto policy = test_policy();
    policy.max_depth = 1;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const CLI cli = explorer.explore("prog");

    ASSERT_TRUE(cli.root.explored);

    const auto* alpha = find_command(cli.root.subcommands, "alpha");
    ASSERT_NE(alpha, nullptr);
    EXPECT_TRUE(alpha->explored);
    ASSERT_EQ(alpha->subcommands.size(), 2U);

    for (const auto& child : alpha->subcommands) {
        EXPECT_FALSE(child.explored);
        EXPECT_EQ(child.exploration_status, ExplorationStatus::NotExplored);
    }
}

TEST(ExplorerTest, RespectsMaximumCommandCount) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", kRootHelp);
    add_help(runner, "prog alpha --help", kAlphaHelp);
    add_help(runner, "prog beta --help", kBetaHelp);

    auto policy = test_policy();
    policy.max_commands = 1;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const CLI cli = explorer.explore("prog");

    ASSERT_TRUE(cli.root.explored);
    ASSERT_EQ(cli.root.subcommands.size(), 2U);

    for (const auto& child : cli.root.subcommands) {
        EXPECT_FALSE(child.explored);
        EXPECT_EQ(child.exploration_status, ExplorationStatus::NotExplored);
    }
}

TEST(ExplorerTest, PreservesSiblingsWhenAChildFails) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", kRootHelp);
    add_help(runner, "prog beta --help", kBetaHelp);

    parser::GenericParser help_parser;
    ExplorationContext context(test_policy());
    Explorer explorer(runner, help_parser, test_policy());

    const CLI cli = explorer.explore("prog", context);

    ASSERT_TRUE(cli.root.explored);
    EXPECT_EQ(cli.root.exploration_status, ExplorationStatus::Partial);

    const auto* alpha = find_command(cli.root.subcommands, "alpha");
    ASSERT_NE(alpha, nullptr);
    EXPECT_FALSE(alpha->explored);
    EXPECT_EQ(alpha->exploration_status, ExplorationStatus::Failed);

    const auto* beta = find_command(cli.root.subcommands, "beta");
    ASSERT_NE(beta, nullptr);
    EXPECT_TRUE(beta->explored);

    EXPECT_EQ(context.failed(), 1U);
}

TEST(ExplorerTest, CancellationStopsFurtherExploration) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", kRootHelp);
    add_help(runner, "prog alpha --help", kAlphaHelp);
    add_help(runner, "prog beta --help", kBetaHelp);

    parser::GenericParser help_parser;
    ExplorationContext context(test_policy());

    runner.on_run = [&](const std::string&) { context.request_cancel(); };

    Explorer explorer(runner, help_parser, test_policy());
    const CLI cli = explorer.explore("prog", context);

    EXPECT_TRUE(context.cancelled());
    ASSERT_TRUE(cli.root.explored);

    for (const auto& child : cli.root.subcommands) {
        EXPECT_FALSE(child.explored);
        EXPECT_EQ(child.exploration_status, ExplorationStatus::NotExplored);
    }
}

TEST(ExplorerTest, DetectsVersionWithConfiguredProbe) {
    FakeProcessRunner runner;

    add_help(runner, "prog --version", "prog 1.2.3\n");
    add_help(runner, "prog --help", kRootHelp);
    add_help(runner, "prog alpha --help", kAlphaHelp);
    add_help(runner, "prog beta --help", kBetaHelp);

    auto policy = test_policy();
    policy.inspect_version = true;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const CLI cli = explorer.explore("prog");

    ASSERT_TRUE(cli.version.has_value());
    EXPECT_EQ(*cli.version, "prog 1.2.3");
    ASSERT_TRUE(cli.root.explored);
}

TEST(ExplorerTest, RejectsOutputThatIsNotHelp) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", "random output that is not help\n");

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, test_policy());

    const CLI cli = explorer.explore("prog");

    EXPECT_FALSE(cli.root.explored);
    EXPECT_FALSE(cli.root.has_help);
    EXPECT_EQ(cli.root.exploration_status, ExplorationStatus::Failed);
    EXPECT_EQ(cli.discovery.status, DiscoveryStatus::Failed);
}

TEST(ExplorerTest, DepthZeroListsChildrenWithoutExploringThem) {
    FakeProcessRunner runner;

    add_help(runner, "prog --help", kRootHelp);

    auto policy = test_policy();
    policy.max_depth = 0;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const CLI cli = explorer.explore("prog");

    ASSERT_TRUE(cli.root.explored);
    ASSERT_EQ(cli.root.subcommands.size(), 2U);

    for (const auto& child : cli.root.subcommands) {
        EXPECT_FALSE(child.explored);
        EXPECT_EQ(child.exploration_status, ExplorationStatus::NotExplored);
    }
}

TEST(ExplorerTest, ExploresFocusedPathWithoutProbingRoot) {
    FakeProcessRunner runner;

    add_help(runner, "prog alpha --help", kAlphaHelp);

    auto policy = test_policy();
    policy.max_depth = 0;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const CLI cli = explorer.explore_path("prog", {"alpha"});

    EXPECT_EQ(cli.root.name, "alpha");
    EXPECT_EQ(
        cli.root.command_path,
        (std::vector<std::string>{"prog", "alpha"})
    );
    ASSERT_TRUE(cli.root.explored);
    ASSERT_EQ(cli.root.subcommands.size(), 2U);

    for (const auto& child : cli.root.subcommands) {
        EXPECT_FALSE(child.explored);
        EXPECT_EQ(child.exploration_status, ExplorationStatus::NotExplored);
    }

    EXPECT_EQ(
        runner.calls,
        (std::vector<std::string>{"prog alpha --help"})
    );
}

TEST(ExplorerTest, ExploresFocusedPathDescendantsRelativeToTarget) {
    FakeProcessRunner runner;

    add_help(runner, "prog alpha --help", kAlphaHelp);
    add_help(runner, "prog alpha one --help", kOneHelp);
    add_help(runner, "prog alpha two --help", kTwoHelp);

    auto policy = test_policy();
    policy.max_depth = 1;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, policy);

    const CLI cli = explorer.explore_path("prog", {"alpha"});

    ASSERT_TRUE(cli.root.explored);
    ASSERT_EQ(cli.root.subcommands.size(), 2U);

    for (const auto& child : cli.root.subcommands)
        EXPECT_TRUE(child.explored);

    EXPECT_EQ(
        runner.calls,
        (std::vector<std::string>{
            "prog alpha --help",
            "prog alpha one --help",
            "prog alpha two --help",
        })
    );
}

TEST(ExplorerTest, ReportsFocusedPathFailureWithoutRootFallback) {
    FakeProcessRunner runner;

    parser::GenericParser help_parser;
    Explorer explorer(runner, help_parser, test_policy());

    const CLI cli = explorer.explore_path("prog", {"missing"});

    EXPECT_FALSE(cli.root.explored);
    EXPECT_EQ(cli.root.exploration_status, ExplorationStatus::Failed);
    EXPECT_EQ(cli.discovery.status, DiscoveryStatus::Failed);
    EXPECT_EQ(
        runner.calls,
        (std::vector<std::string>{
            "prog missing --help",
            "prog missing -h",
            "prog missing help",
        })
    );
}
