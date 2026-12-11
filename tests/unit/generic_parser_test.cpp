#include "wraio/parser/generic_parser.hpp"

#include "wraio/core/types.hpp"
#include "wraio/model/argument.hpp"
#include "wraio/model/command.hpp"
#include "wraio/model/option.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef WRAIO_FIXTURE_DIR
#define WRAIO_FIXTURE_DIR ""
#endif

namespace {

using namespace wraio;
using namespace wraio::parser;

std::string read_fixture(const std::string& name) {
    const std::string path = std::string(WRAIO_FIXTURE_DIR) + "/" + name;
    std::ifstream file(path);

    if (!file)
        throw std::runtime_error("cannot open fixture: " + path);

    std::ostringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

const Option* find_option(
    const std::vector<Option>& options,
    const std::string& long_name
) {
    for (const auto& option : options) {
        if (option.long_name.has_value() && *option.long_name == long_name)
            return &option;
    }

    return nullptr;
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

const Argument* find_argument(
    const std::vector<Argument>& arguments,
    const std::string& name
) {
    for (const auto& argument : arguments) {
        if (argument.name == name)
            return &argument;
    }

    return nullptr;
}

bool has_choice(const Option& option, const std::string& value) {
    return std::find(option.choices.begin(), option.choices.end(), value) !=
           option.choices.end();
}

} // namespace

TEST(GenericParserTest, ParsesGnuStyleHelp) {
    const auto result = GenericParser{}.parse("tar", read_fixture("gnu_help.txt"));

    ASSERT_TRUE(result.recognized_help);
    ASSERT_TRUE(result.command.usage.has_value());
    EXPECT_NE(result.command.usage->find("tar"), std::string::npos);
    EXPECT_FALSE(result.command.description.empty());
    EXPECT_EQ(result.command.options.size(), 6U);
    EXPECT_FALSE(result.command.examples.empty());

    const auto* file = find_option(result.command.options, "--file");
    ASSERT_NE(file, nullptr);
    EXPECT_TRUE(file->takes_value);
    ASSERT_TRUE(file->value_name.has_value());
    EXPECT_EQ(*file->value_name, "ARCHIVE");

    const auto* help = find_option(result.command.options, "--help");
    ASSERT_NE(help, nullptr);
    EXPECT_EQ(help->value_type, ValueType::Boolean);

    const auto* file_arg = find_argument(result.command.arguments, "FILE");
    ASSERT_NE(file_arg, nullptr);
    EXPECT_TRUE(file_arg->variadic);
    EXPECT_FALSE(file_arg->required);
}

TEST(GenericParserTest, ParsesPythonArgparseHelp) {
    const auto result = GenericParser{}.parse(
        "mytool",
        read_fixture("python_argparse.txt")
    );

    ASSERT_TRUE(result.recognized_help);
    ASSERT_TRUE(result.command.usage.has_value());
    EXPECT_NE(result.command.usage->find("mytool"), std::string::npos);

    const auto* input = find_argument(result.command.arguments, "input");
    ASSERT_NE(input, nullptr);
    EXPECT_TRUE(input->required);

    ASSERT_NE(find_argument(result.command.arguments, "extra"), nullptr);

    const auto* verbose = find_option(result.command.options, "--verbose");
    ASSERT_NE(verbose, nullptr);
    EXPECT_EQ(verbose->value_type, ValueType::Boolean);

    const auto* output = find_option(result.command.options, "--output");
    ASSERT_NE(output, nullptr);
    EXPECT_TRUE(output->takes_value);
    ASSERT_TRUE(output->value_name.has_value());
    EXPECT_EQ(*output->value_name, "FILE");

    const auto* mode = find_option(result.command.options, "--mode");
    ASSERT_NE(mode, nullptr);
    EXPECT_EQ(mode->value_type, ValueType::Choice);
    ASSERT_EQ(mode->choices.size(), 2U);
    EXPECT_TRUE(has_choice(*mode, "fast"));
    EXPECT_TRUE(has_choice(*mode, "slow"));
    ASSERT_TRUE(mode->default_value.has_value());
    EXPECT_EQ(*mode->default_value, "fast");
}

TEST(GenericParserTest, ParsesDockerStyleHelp) {
    const auto result = GenericParser{}.parse(
        "docker",
        read_fixture("docker_help.txt")
    );

    ASSERT_TRUE(result.recognized_help);
    EXPECT_EQ(result.command.options.size(), 6U);
    EXPECT_EQ(result.command.subcommands.size(), 6U);

    EXPECT_NE(find_command(result.command.subcommands, "container"), nullptr);
    EXPECT_NE(find_command(result.command.subcommands, "image"), nullptr);
    EXPECT_NE(find_command(result.command.subcommands, "builder"), nullptr);
    EXPECT_NE(find_command(result.command.subcommands, "run"), nullptr);

    const auto* debug = find_option(result.command.options, "--debug");
    ASSERT_NE(debug, nullptr);
    ASSERT_TRUE(debug->short_name.has_value());
    EXPECT_EQ(*debug->short_name, "-D");
    EXPECT_EQ(debug->value_type, ValueType::Boolean);

    const auto* host = find_option(result.command.options, "--host");
    ASSERT_NE(host, nullptr);
    EXPECT_TRUE(host->takes_value);
    ASSERT_TRUE(host->value_name.has_value());
    EXPECT_EQ(*host->value_name, "list");

    const auto* level = find_option(result.command.options, "--log-level");
    ASSERT_NE(level, nullptr);
    EXPECT_EQ(level->value_type, ValueType::Choice);
    EXPECT_TRUE(has_choice(*level, "debug"));
    EXPECT_TRUE(has_choice(*level, "info"));
    EXPECT_TRUE(has_choice(*level, "warn"));
    EXPECT_TRUE(has_choice(*level, "error"));

    const auto* config = find_option(result.command.options, "--config");
    ASSERT_NE(config, nullptr);
    ASSERT_TRUE(config->default_value.has_value());
    EXPECT_EQ(*config->default_value, "/root/.docker");
}

TEST(GenericParserTest, ParsesAzureStyleHelp) {
    const auto result = GenericParser{}.parse("az", read_fixture("azure_help.txt"));

    ASSERT_TRUE(result.recognized_help);
    EXPECT_EQ(result.command.subcommands.size(), 3U);
    EXPECT_NE(find_command(result.command.subcommands, "account"), nullptr);
    EXPECT_NE(find_command(result.command.subcommands, "group"), nullptr);
    EXPECT_NE(find_command(result.command.subcommands, "vm"), nullptr);
    EXPECT_EQ(result.command.options.size(), 3U);
    EXPECT_FALSE(result.command.examples.empty());
}

TEST(GenericParserTest, ParsesCobraStyleHelp) {
    const auto result = GenericParser{}.parse(
        "thing",
        read_fixture("cobra_help.txt")
    );

    ASSERT_TRUE(result.recognized_help);
    EXPECT_EQ(result.command.subcommands.size(), 3U);
    EXPECT_NE(find_command(result.command.subcommands, "serve"), nullptr);

    EXPECT_EQ(result.command.options.size(), 2U);
    EXPECT_EQ(result.command.global_options.size(), 1U);

    const auto* config = find_option(result.command.global_options, "--config");
    ASSERT_NE(config, nullptr);
    EXPECT_EQ(config->scope, OptionScope::Global);
    ASSERT_TRUE(config->default_value.has_value());
    EXPECT_EQ(*config->default_value, "$HOME/.thing.yaml");
    EXPECT_EQ(config->description.find("Use "), std::string::npos);

    EXPECT_EQ(find_option(result.command.options, "--help") != nullptr, true);
}

TEST(GenericParserTest, ParsesClapStyleHelp) {
    const auto result = GenericParser{}.parse("prog", read_fixture("clap_help.txt"));

    ASSERT_TRUE(result.recognized_help);
    EXPECT_EQ(result.command.subcommands.size(), 3U);
    EXPECT_NE(find_command(result.command.subcommands, "add"), nullptr);
    EXPECT_NE(find_command(result.command.subcommands, "remove"), nullptr);

    const auto* name = find_argument(result.command.arguments, "NAME");
    ASSERT_NE(name, nullptr);
    EXPECT_FALSE(name->required);

    const auto* config = find_option(result.command.options, "--config");
    ASSERT_NE(config, nullptr);
    EXPECT_TRUE(config->takes_value);
    ASSERT_TRUE(config->value_name.has_value());
    EXPECT_EQ(*config->value_name, "FILE");

    const auto* verbose = find_option(result.command.options, "--verbose");
    ASSERT_NE(verbose, nullptr);
    EXPECT_TRUE(verbose->repeatable);
}

TEST(GenericParserTest, ParsesGitStyleHelpWithoutInventingCommands) {
    const auto result = GenericParser{}.parse("git", read_fixture("git_help.txt"));

    ASSERT_TRUE(result.recognized_help);
    ASSERT_TRUE(result.command.usage.has_value());
    EXPECT_NE(result.command.usage->find("git"), std::string::npos);

    EXPECT_EQ(result.command.options.size(), 2U);
    EXPECT_NE(find_option(result.command.options, "--version"), nullptr);
    EXPECT_NE(find_option(result.command.options, "--help"), nullptr);

    // Prose group headings are not commands; the generic parser must not
    // invent a hierarchy it cannot verify.
    EXPECT_TRUE(result.command.subcommands.empty());
}

TEST(GenericParserTest, RejectsNonHelpOutput) {
    const auto result = GenericParser{}.parse(
        "unknown",
        "this is just arbitrary program output\nwith no help structure\n"
    );

    EXPECT_FALSE(result.recognized_help);
    EXPECT_FALSE(result.command.usage.has_value());
    EXPECT_TRUE(result.command.options.empty());
    EXPECT_EQ(
        result.command.discovery.status,
        DiscoveryStatus::Unavailable
    );
}
