#include "clintrospect/storage/json_storage.hpp"

#include "clintrospect/core/errors.hpp"
#include "clintrospect/core/types.hpp"
#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/example.hpp"
#include "clintrospect/model/option.hpp"

#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <unistd.h>

namespace {

using namespace clintrospect;
namespace fs = std::filesystem;

std::string temp_path(const std::string& suffix) {
    static int counter = 0;

    return (
        fs::temp_directory_path() /
        ("clintrospect_json_" + std::to_string(::getpid()) + "_" +
         std::to_string(counter++) + suffix)
    ).string();
}

void write_file(const std::string& path, const std::string& contents) {
    std::ofstream file(path, std::ios::binary | std::ios::trunc);
    file << contents;
}

Option make_option() {
    Option option;
    option.short_name = "-H";
    option.long_name = "--host";
    option.description = "Daemon socket to connect to";
    option.value_name = "list";
    option.takes_value = true;
    option.repeatable = true;
    option.value_type = ValueType::String;
    option.scope = OptionScope::Local;

    return option;
}

CLI make_cli() {
    CLI cli;
    cli.executable = "docker";
    cli.executable_path = "/usr/bin/docker";
    cli.version = "24.0.0";
    cli.description = "A self-sufficient runtime";
    cli.discovery.status = DiscoveryStatus::Discovered;
    cli.discovery.provenance = Provenance::Help;
    cli.discovery.confidence = 0.9;
    cli.discovery.source = "help";
    cli.discovery.diagnostics = {"root diagnostic"};

    Command root;
    root.name = "docker";
    root.description = "root command";
    root.usage = "docker [OPTIONS] COMMAND";
    root.command_path = {"docker"};
    root.explored = true;
    root.has_help = true;
    root.exploration_status = ExplorationStatus::Explored;
    root.discovery.status = DiscoveryStatus::Discovered;
    root.discovery.provenance = Provenance::Help;
    root.discovery.confidence = 0.8;
    root.options.push_back(make_option());

    Option global;
    global.long_name = "--config";
    global.description = "Config file";
    global.value_name = "FILE";
    global.takes_value = true;
    global.value_type = ValueType::Path;
    global.scope = OptionScope::Global;
    root.global_options.push_back(global);

    Argument argument;
    argument.name = "FILE";
    argument.description = "Input file";
    argument.required = true;
    argument.variadic = true;
    argument.value_type = ValueType::Path;
    argument.positional_index = 0;
    root.arguments.push_back(argument);

    Example example;
    example.command = "docker run busybox";
    example.description = "Run a container";
    example.source = "help";
    root.examples.push_back(example);

    CommandSection local_options;
    local_options.title = "Options";
    local_options.kind = SectionKind::Options;

    SectionEntry host_entry;
    host_entry.kind = SectionEntryKind::Option;
    host_entry.label = "-H, --host list";
    host_entry.description = "Daemon socket to connect to";
    host_entry.lines = {"-H, --host list  Daemon socket to connect to"};
    local_options.entries.push_back(host_entry);

    root.sections.push_back(local_options);

    CommandSection global_options;
    global_options.title = "Global Arguments";
    global_options.kind = SectionKind::Options;

    SectionEntry config_entry;
    config_entry.kind = SectionEntryKind::Option;
    config_entry.label = "--config FILE";
    config_entry.description = "Config file";
    config_entry.global = true;
    config_entry.lines = {"--config FILE  Config file"};
    global_options.entries.push_back(config_entry);

    root.sections.push_back(global_options);

    Command child;
    child.name = "container";
    child.description = "Manage containers";
    child.command_path = {"docker", "container"};
    child.explored = true;
    child.has_help = true;
    child.exploration_status = ExplorationStatus::Explored;
    child.options.push_back(make_option());
    root.subcommands.push_back(child);

    cli.root = root;

    return cli;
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

} // namespace

TEST(JsonStorageTest, SaveLoadRoundTripPreservesNestedCommands) {
    const std::string path = temp_path(".json");
    JsonStorage storage;

    const CLI original = make_cli();

    ASSERT_FALSE(storage.save(original, path));

    const auto loaded = storage.load(path);

    ASSERT_TRUE(loaded.ok()) << loaded.error.message;

    EXPECT_EQ(loaded.value.executable, "docker");
    ASSERT_TRUE(loaded.value.executable_path.has_value());
    EXPECT_EQ(*loaded.value.executable_path, "/usr/bin/docker");
    ASSERT_TRUE(loaded.value.version.has_value());
    EXPECT_EQ(*loaded.value.version, "24.0.0");
    EXPECT_EQ(loaded.value.discovery.confidence, 0.9);

    ASSERT_TRUE(loaded.value.root.usage.has_value());
    EXPECT_EQ(*loaded.value.root.usage, "docker [OPTIONS] COMMAND");
    ASSERT_EQ(loaded.value.root.options.size(), 1U);
    EXPECT_EQ(*loaded.value.root.options.front().short_name, "-H");
    EXPECT_TRUE(loaded.value.root.options.front().repeatable);

    ASSERT_EQ(loaded.value.root.global_options.size(), 1U);
    EXPECT_EQ(
        loaded.value.root.global_options.front().scope,
        OptionScope::Global
    );

    ASSERT_EQ(loaded.value.root.arguments.size(), 1U);
    EXPECT_TRUE(loaded.value.root.arguments.front().variadic);

    ASSERT_EQ(loaded.value.root.examples.size(), 1U);
    EXPECT_EQ(
        loaded.value.root.examples.front().command,
        "docker run busybox"
    );

    ASSERT_EQ(loaded.value.root.sections.size(), 2U);
    EXPECT_EQ(loaded.value.root.sections[0].title, "Options");
    EXPECT_EQ(loaded.value.root.sections[0].kind, SectionKind::Options);
    ASSERT_EQ(loaded.value.root.sections[0].entries.size(), 1U);
    EXPECT_EQ(
        loaded.value.root.sections[0].entries.front().kind,
        SectionEntryKind::Option
    );
    EXPECT_EQ(
        loaded.value.root.sections[0].entries.front().label,
        "-H, --host list"
    );
    EXPECT_EQ(loaded.value.root.sections[1].title, "Global Arguments");
    EXPECT_TRUE(loaded.value.root.sections[1].entries.front().global);

    ASSERT_EQ(loaded.value.root.subcommands.size(), 1U);
    const auto* container =
        find_command(loaded.value.root.subcommands, "container");
    ASSERT_NE(container, nullptr);
    EXPECT_EQ(container->command_path.size(), 2U);
    EXPECT_TRUE(container->explored);

    fs::remove(path);
}

TEST(JsonStorageTest, LoadsDocumentWithMissingOptionalFields) {
    const std::string path = temp_path(".json");
    write_file(
        path,
        R"({"schema_version":1,"executable":"x","root":{"name":"x"}})"
    );

    JsonStorage storage;
    const auto loaded = storage.load(path);

    ASSERT_TRUE(loaded.ok()) << loaded.error.message;
    EXPECT_EQ(loaded.value.executable, "x");
    EXPECT_FALSE(loaded.value.version.has_value());
    EXPECT_FALSE(loaded.value.root.usage.has_value());
    EXPECT_TRUE(loaded.value.root.options.empty());
    EXPECT_TRUE(loaded.value.root.subcommands.empty());
    EXPECT_TRUE(loaded.value.root.sections.empty());
    EXPECT_EQ(
        loaded.value.root.exploration_status,
        ExplorationStatus::NotExplored
    );

    fs::remove(path);
}

TEST(JsonStorageTest, AcceptsLegacyCommandsKey) {
    const std::string path = temp_path(".json");
    write_file(
        path,
        R"({"schema_version":1,"executable":"x","root":{"name":"x",)"
        R"("commands":[{"name":"child","explored":true}]}})"
    );

    JsonStorage storage;
    const auto loaded = storage.load(path);

    ASSERT_TRUE(loaded.ok()) << loaded.error.message;
    ASSERT_EQ(loaded.value.root.subcommands.size(), 1U);
    EXPECT_EQ(loaded.value.root.subcommands.front().name, "child");

    fs::remove(path);
}

TEST(JsonStorageTest, RejectsMalformedJson) {
    const std::string path = temp_path(".json");
    write_file(path, "{ this is not json ");

    JsonStorage storage;
    const auto loaded = storage.load(path);

    EXPECT_FALSE(loaded.ok());
    EXPECT_EQ(loaded.error.code, ErrorCode::SchemaError);

    EXPECT_EQ(storage.validate(path).code, ErrorCode::SchemaError);

    fs::remove(path);
}

TEST(JsonStorageTest, RejectsUnsupportedSchemaVersion) {
    const std::string path = temp_path(".json");
    write_file(
        path,
        R"({"schema_version":999,"executable":"x","root":{"name":"x"}})"
    );

    JsonStorage storage;
    const auto loaded = storage.load(path);

    EXPECT_FALSE(loaded.ok());
    EXPECT_EQ(loaded.error.code, ErrorCode::SchemaError);
    EXPECT_NE(loaded.error.message.find("999"), std::string::npos);

    fs::remove(path);
}

TEST(JsonStorageTest, RejectsMissingRequiredFields) {
    const std::string path = temp_path(".json");
    write_file(path, R"({"schema_version":1,"executable":"x"})");

    JsonStorage storage;
    const auto loaded = storage.load(path);

    EXPECT_FALSE(loaded.ok());
    EXPECT_EQ(loaded.error.code, ErrorCode::SchemaError);
    EXPECT_NE(loaded.error.message.find("root"), std::string::npos);

    fs::remove(path);
}

TEST(JsonStorageTest, RejectsMalformedSections) {
    const std::string path = temp_path(".json");
    write_file(
        path,
        R"({"schema_version":1,"executable":"x","root":{"name":"x",)"
        R"("sections":[{"title":"Options","kind":"Options","entries":{}}]}})"
    );

    JsonStorage storage;
    const auto loaded = storage.load(path);

    EXPECT_FALSE(loaded.ok());
    EXPECT_EQ(loaded.error.code, ErrorCode::SchemaError);
    EXPECT_NE(loaded.error.message.find("entries"), std::string::npos);

    fs::remove(path);
}

TEST(JsonStorageTest, ValidateAcceptsSavedDocument) {
    const std::string path = temp_path(".json");

    JsonStorage storage;
    ASSERT_FALSE(storage.save(make_cli(), path));

    EXPECT_FALSE(storage.validate(path));

    fs::remove(path);
}

TEST(JsonStorageTest, SaveOverwritesExistingDocumentAtomically) {
    const std::string path = temp_path(".json");
    JsonStorage storage;

    auto first = make_cli();
    first.executable = "first";
    ASSERT_FALSE(storage.save(first, path));

    auto second = make_cli();
    second.executable = "second";
    ASSERT_FALSE(storage.save(second, path));

    const auto loaded = storage.load(path);
    ASSERT_TRUE(loaded.ok()) << loaded.error.message;
    EXPECT_EQ(loaded.value.executable, "second");

    fs::remove(path);
}

TEST(JsonStorageTest, SaveToMissingDirectoryFails) {
    JsonStorage storage;

    const std::string path =
        "/nonexistent-clintrospect-dir/subdir/model.json";

    const auto error = storage.save(make_cli(), path);
    EXPECT_EQ(error.code, ErrorCode::IoError);
}

TEST(JsonStorageTest, UpdateMergesWithoutDiscardingExistingChildren) {
    const std::string path = temp_path(".json");
    JsonStorage storage;

    CLI base;
    base.executable = "tool";
    base.root.name = "tool";
    base.root.explored = true;
    base.root.exploration_status = ExplorationStatus::Explored;

    Command alpha;
    alpha.name = "alpha";
    alpha.explored = true;
    alpha.exploration_status = ExplorationStatus::Explored;
    base.root.subcommands.push_back(alpha);

    CommandSection base_section;
    base_section.title = "Base";
    base_section.kind = SectionKind::Other;
    base.root.sections.push_back(base_section);

    ASSERT_FALSE(storage.save(base, path));

    CLI incoming;
    incoming.executable = "tool";
    incoming.root.name = "tool";

    Command beta;
    beta.name = "beta";
    beta.explored = true;
    beta.exploration_status = ExplorationStatus::Explored;
    incoming.root.subcommands.push_back(beta);

    CommandSection incoming_section;
    incoming_section.title = "Incoming";
    incoming_section.kind = SectionKind::Commands;
    incoming.root.sections.push_back(incoming_section);

    ASSERT_FALSE(storage.update(incoming, path));

    const auto loaded = storage.load(path);
    ASSERT_TRUE(loaded.ok()) << loaded.error.message;

    EXPECT_NE(find_command(loaded.value.root.subcommands, "alpha"), nullptr);
    EXPECT_NE(find_command(loaded.value.root.subcommands, "beta"), nullptr);

    ASSERT_EQ(loaded.value.root.sections.size(), 1U);
    EXPECT_EQ(loaded.value.root.sections.front().title, "Incoming");

    fs::remove(path);
}

TEST(JsonStorageTest, UpdateCreatesFileWhenMissing) {
    const std::string path = temp_path(".json");

    JsonStorage storage;

    CLI cli;
    cli.executable = "fresh";
    cli.root.name = "fresh";

    ASSERT_FALSE(storage.update(cli, path));
    EXPECT_TRUE(fs::exists(path));

    const auto loaded = storage.load(path);
    ASSERT_TRUE(loaded.ok()) << loaded.error.message;
    EXPECT_EQ(loaded.value.executable, "fresh");

    fs::remove(path);
}
