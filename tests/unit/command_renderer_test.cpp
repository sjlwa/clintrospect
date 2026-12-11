#include "clintrospect/query/command_renderer.hpp"

#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/example.hpp"
#include "clintrospect/model/option.hpp"
#include "clintrospect/model/section.hpp"

#include <gtest/gtest.h>

#include <string>

namespace {

using namespace clintrospect;

Command make_command() {
    Command command;
    command.name = "widget";
    command.command_path = {"widget"};
    command.description = "Manage widgets.";
    return command;
}

} // namespace

TEST(CommandRendererTest, RendersOriginalSectionsInOrder) {
    Command command = make_command();

    CommandSection preamble;
    preamble.kind = SectionKind::Description;

    SectionEntry description;
    description.kind = SectionEntryKind::Text;
    description.lines = {"Manage widgets."};
    preamble.entries.push_back(description);
    command.sections.push_back(preamble);

    CommandSection widgets;
    widgets.title = "Widgets";
    widgets.kind = SectionKind::Commands;

    SectionEntry alpha;
    alpha.kind = SectionEntryKind::Command;
    alpha.label = "alpha";
    alpha.description = "Alpha widget";
    alpha.lines = {"alpha   Alpha widget"};
    widgets.entries.push_back(alpha);
    command.sections.push_back(widgets);

    CommandSection notes;
    notes.title = "See Also";
    notes.kind = SectionKind::Other;

    SectionEntry note;
    note.kind = SectionEntryKind::Text;
    note.lines = {"This tool is experimental."};
    notes.entries.push_back(note);
    command.sections.push_back(notes);

    const std::string rendered = CommandRenderer{}.render(command);

    EXPECT_EQ(
        rendered,
        "widget\n"
        "Manage widgets.\n"
        "\n"
        "Widgets:\n"
        "  alpha  Alpha widget\n"
        "\n"
        "See Also:\n"
        "  This tool is experimental.\n"
    );
}

TEST(CommandRendererTest, FallsBackToNormalizedFieldsWithoutSections) {
    Command command = make_command();
    command.usage = "widget [OPTIONS]";

    Argument argument;
    argument.name = "FILE";
    argument.description = "Input file";
    argument.required = true;
    command.arguments.push_back(argument);

    Option option;
    option.long_name = "--verbose";
    option.description = "Verbose output";
    command.options.push_back(option);

    Example example;
    example.command = "widget --verbose file";
    command.examples.push_back(example);

    const std::string rendered = CommandRenderer{}.render(command);

    EXPECT_NE(rendered.find("\nUsage: widget [OPTIONS]\n"), std::string::npos);
    EXPECT_NE(rendered.find("\nArguments:\n"), std::string::npos);
    EXPECT_NE(rendered.find("\nOptions:\n"), std::string::npos);
    EXPECT_NE(rendered.find("\nExamples:\n"), std::string::npos);
}

TEST(CommandRendererTest, RendersOptionsGroupedByOriginalSections) {
    Command command = make_command();

    CommandSection arguments;
    arguments.title = "Arguments";
    arguments.kind = SectionKind::Options;

    SectionEntry tag;
    tag.kind = SectionEntryKind::Option;
    tag.label = "--tag";
    tag.description = "A tag";
    arguments.entries.push_back(tag);
    command.sections.push_back(arguments);

    CommandSection globals;
    globals.title = "Global Arguments";
    globals.kind = SectionKind::Options;

    SectionEntry debug;
    debug.kind = SectionEntryKind::Option;
    debug.label = "--debug";
    debug.description = "Debug logging";
    debug.global = true;
    globals.entries.push_back(debug);
    command.sections.push_back(globals);

    const std::string rendered = CommandRenderer{}.render_options(command);

    EXPECT_EQ(
        rendered,
        "Arguments:\n"
        "  --tag  A tag\n"
        "\n"
        "Global Arguments:\n"
        "  --debug  Debug logging\n"
    );
}

TEST(CommandRendererTest, FallsBackToFlatOptionsWithoutSections) {
    Command command = make_command();

    Option local;
    local.long_name = "--verbose";
    local.description = "Verbose output";
    command.options.push_back(local);

    Option global;
    global.long_name = "--config";
    global.value_name = "FILE";
    global.takes_value = true;
    global.description = "Config file";
    global.scope = OptionScope::Global;
    command.global_options.push_back(global);

    const std::string rendered = CommandRenderer{}.render_options(command);

    EXPECT_EQ(
        rendered,
        "  --verbose  Verbose output\n"
        "  --config FILE  Config file\n"
    );
}
