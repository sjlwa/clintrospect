#include "clintrospect/cli/command_line.hpp"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {

using namespace clintrospect;
using namespace clintrospect::cli;

TEST(CommandLineTest, SplitsPlainCommand) {
    const auto result = split_command_line("az group --help");

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(
        result.value,
        (std::vector<std::string>{"az", "group", "--help"})
    );
}

TEST(CommandLineTest, SplitsQuotedSegments) {
    const auto result =
        split_command_line("docker \"container name\" '--help'");

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(
        result.value,
        (std::vector<std::string>{"docker", "container name", "--help"})
    );
}

TEST(CommandLineTest, SupportsBackslashEscapes) {
    const auto result =
        split_command_line("az group\\ name \"quoted \\\"value\\\"\"");

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(
        result.value,
        (std::vector<std::string>{"az", "group name", "quoted \"value\""})
    );
}

TEST(CommandLineTest, PreservesEmptyQuotedToken) {
    const auto result = split_command_line("az \"\" group");

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(
        result.value,
        (std::vector<std::string>{"az", "", "group"})
    );
}

TEST(CommandLineTest, RejectsUnterminatedQuotes) {
    const auto single = split_command_line("az 'group");
    ASSERT_FALSE(single.ok());
    EXPECT_NE(single.error.message.find("single quote"), std::string::npos);

    const auto double_quote = split_command_line("az \"group");
    ASSERT_FALSE(double_quote.ok());
    EXPECT_NE(
        double_quote.error.message.find("double quote"),
        std::string::npos
    );
}

TEST(CommandLineTest, ParsesFocusedTargetAndStripsHelpMarker) {
    const auto result = parse_inspect_target({"az group --help"});

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.value.executable, "az");
    EXPECT_EQ(result.value.command_path, (std::vector<std::string>{"group"}));
}

TEST(CommandLineTest, ParsesMultiplePositionalsAsOneCommand) {
    const auto result =
        parse_inspect_target({"docker", "container", "--help"});

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.value.executable, "docker");
    EXPECT_EQ(
        result.value.command_path,
        (std::vector<std::string>{"container"})
    );
}

TEST(CommandLineTest, AcceptsTargetWithoutHelpMarker) {
    const auto result = parse_inspect_target({"docker container"});

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.value.executable, "docker");
    EXPECT_EQ(
        result.value.command_path,
        (std::vector<std::string>{"container"})
    );
}

TEST(CommandLineTest, AcceptsQuotedPathElements) {
    const auto result =
        parse_inspect_target({"az \"group name\" --help"});

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.value.executable, "az");
    EXPECT_EQ(
        result.value.command_path,
        (std::vector<std::string>{"group name"})
    );
}

TEST(CommandLineTest, PreservesQuotedElementsAcrossPositionals) {
    const auto result =
        parse_inspect_target({"az", "\"group name\"", "--help"});

    ASSERT_TRUE(result.ok());
    EXPECT_EQ(result.value.executable, "az");
    EXPECT_EQ(
        result.value.command_path,
        (std::vector<std::string>{"group name"})
    );
}

TEST(CommandLineTest, RejectsMissingExecutable) {
    EXPECT_FALSE(parse_inspect_target({}).ok());
    EXPECT_FALSE(parse_inspect_target({"--help"}).ok());
}

TEST(CommandLineTest, RejectsEmptyPathElement) {
    EXPECT_FALSE(parse_inspect_target({"az \"\" --help"}).ok());
}

TEST(CommandLineTest, RejectsNonHelpOptionsInTarget) {
    const auto result =
        parse_inspect_target({"az group --format json --help"});

    ASSERT_FALSE(result.ok());
    EXPECT_NE(
        result.error.message.find("--format"),
        std::string::npos
    );
}

} // namespace
