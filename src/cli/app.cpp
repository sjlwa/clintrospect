#include "clintrospect/cli/app.hpp"

#include "clintrospect/cli/argument_parser.hpp"
#include "clintrospect/cli/command_line.hpp"
#include "clintrospect/core/errors.hpp"
#include "clintrospect/core/types.hpp"
#include "clintrospect/discovery/discovery.hpp"
#include "clintrospect/discovery/exploration_policy.hpp"
#include "clintrospect/execution/process_config.hpp"
#include "clintrospect/execution/process_runner.hpp"
#include "clintrospect/model/argument.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/model/command.hpp"
#include "clintrospect/model/option.hpp"
#include "clintrospect/parser/generic_parser.hpp"
#include "clintrospect/query/command_renderer.hpp"
#include "clintrospect/query/query_engine.hpp"
#include "clintrospect/query/section_renderer.hpp"
#include "clintrospect/query/tree_renderer.hpp"
#include "clintrospect/storage/json_storage.hpp"

#include <chrono>
#include <cstddef>
#include <iostream>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace clintrospect::cli {
namespace {

void print_usage(std::ostream& out) {
    out << "clintrospect - universal CLI introspection engine\n"
        << "\n"
        << "Usage:\n"
        << "  clintrospect <command> [options]\n"
        << "\n"
        << "Commands:\n"
        << "  inspect \"<command>\" [options] Inspect a CLI or focused command\n"
        << "  tree <file.json>              Render a stored command tree\n"
        << "  show <file.json> [path...]    Show details for a command\n"
        << "  search <file.json> <text>     Search commands and options\n"
        << "  options <file.json> [path...] List options for a command\n"
        << "  export <file.json> -o <file>  Re-serialize a stored model\n"
        << "  validate <file.json>          Validate a stored model\n"
        << "  version                       Show the CLINTROSPECT version\n"
        << "  help                          Show this help message\n";
}

std::string join(const std::vector<std::string>& parts, char separator = ' ') {
    std::string result;

    for (const auto& part : parts) {
        if (!result.empty())
            result.push_back(separator);

        result += part;
    }

    return result;
}

std::string inspect_display(const InspectTarget& target) {
    std::vector<std::string> parts{target.executable};
    parts.insert(
        parts.end(),
        target.command_path.begin(),
        target.command_path.end()
    );

    return join(parts);
}

std::size_t count_commands(const Command& command) {
    std::size_t total = 1;

    for (const auto& child : command.subcommands)
        total += count_commands(child);

    return total;
}

std::string option_signature(const Option& option) {
    std::string result;

    if (option.short_name.has_value())
        result = *option.short_name;

    if (option.long_name.has_value()) {
        if (!result.empty())
            result += ", ";

        result += *option.long_name;
    }

    if (option.takes_value) {
        result += " ";
        result += option.value_name.has_value() ? *option.value_name : "VALUE";
    }

    return result;
}

bool parse_size(const std::optional<std::string>& text, std::size_t& value) {
    if (!text.has_value())
        return true;

    try {
        std::size_t consumed = 0;
        const auto parsed = std::stoull(*text, &consumed);

        if (consumed != text->size())
            return false;

        value = static_cast<std::size_t>(parsed);
        return true;
    } catch (...) {
        return false;
    }
}

bool parse_milliseconds(
    const std::optional<std::string>& text,
    long long& value
) {
    if (!text.has_value())
        return true;

    try {
        std::size_t consumed = 0;
        const auto parsed = std::stoll(*text, &consumed);

        if (consumed != text->size() || parsed <= 0)
            return false;

        value = parsed;
        return true;
    } catch (...) {
        return false;
    }
}

Result<CLI> load_cli(const std::string& path) {
    JsonStorage storage;
    return storage.load(path);
}

int run_inspect(const std::vector<std::string>& args) {
    ArgumentParser parser(
        {"--mode", "--max-depth", "--max-commands", "--timeout", "--output"},
        {
            "--verbose",
            "--ascii",
            "--status",
            "--descriptions",
            "--detect-version",
            "--tree",
            "-h",
            "--help",
        }
    );

    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.has_flag("--help") || parsed.value.has_flag("-h")) {
        std::cout
            << "Usage: clintrospect inspect \"<executable> [subcommand...] [--help]\" "
               "[options]\n"
            << "\n"
            << "Examples:\n"
            << "  clintrospect inspect az\n"
            << "  clintrospect inspect \"az group --help\"\n"
            << "  clintrospect inspect \"docker container --help\"\n"
            << "  clintrospect inspect \"az group\" --max-depth 1\n"
            << "\n"
            << "Options:\n"
            << "  --mode static|dynamic|both   Exploration mode (default: static)\n"
            << "  --max-depth N                Maximum command depth (default: 0)\n"
            << "  --max-commands N             Maximum commands (default: 500)\n"
            << "  --timeout MS                 Per-process timeout (default: 5000)\n"
            << "  --output FILE                Save the explored model as JSON\n"
            << "  --detect-version             Probe for the executable version\n"
            << "  --tree                       Render the command hierarchy instead\n"
            << "  --verbose                    Show extra information\n"
            << "  --ascii                      Use ASCII tree connectors with --tree\n"
            << "  --status                     Show exploration status markers\n"
            << "  --descriptions               Show entry descriptions\n";
        return 0;
    }

    const auto target_result =
        parse_inspect_target(parsed.value.positionals);

    if (!target_result.ok()) {
        std::cerr << "error: " << target_result.error.message << '\n';
        return 2;
    }

    const InspectTarget target = target_result.value;
    const std::string& executable = target.executable;
    const std::string display = inspect_display(target);
    const std::string mode = parsed.value.value("--mode").value_or("static");

    if (mode == "dynamic") {
        std::cerr
            << "error: dynamic introspection is not implemented yet "
               "(use static or both)\n";
        return 2;
    }

    if (mode != "static" && mode != "both") {
        std::cerr << "error: invalid --mode value: " << mode << '\n';
        return 2;
    }

    std::size_t max_depth = 0;
    std::size_t max_commands = 500;
    long long timeout_ms = 5000;

    if (!parse_size(parsed.value.value("--max-depth"), max_depth)) {
        std::cerr << "error: invalid --max-depth value\n";
        return 2;
    }

    if (!parse_size(parsed.value.value("--max-commands"), max_commands)) {
        std::cerr << "error: invalid --max-commands value\n";
        return 2;
    }

    if (!parse_milliseconds(parsed.value.value("--timeout"), timeout_ms)) {
        std::cerr << "error: invalid --timeout value\n";
        return 2;
    }

    ProcessConfig config;
    config.timeout = std::chrono::milliseconds(timeout_ms);

    PosixProcessRunner runner(config);
    parser::GenericParser help_parser;

    ExplorationPolicy policy;
    policy.max_depth = max_depth;
    policy.max_commands = max_commands;
    policy.inspect_version = parsed.value.has_flag("--detect-version");

    Discovery discovery(runner, help_parser, policy);
    const CLI cli = discovery.discover_path(executable, target.command_path);

    TreeOptions tree_options;
    tree_options.ascii = parsed.value.has_flag("--ascii");
    tree_options.show_descriptions = parsed.value.has_flag("--descriptions");
    tree_options.show_status = parsed.value.has_flag("--status");

    SectionRenderOptions section_options;
    section_options.show_descriptions =
        parsed.value.has_flag("--descriptions");
    section_options.show_status = parsed.value.has_flag("--status");

    if (const auto output = parsed.value.value("--output"); output.has_value()) {
        JsonStorage storage;
        const auto error = storage.save(cli, *output);

        if (error) {
            std::cerr << "error: " << error.message << '\n';
            return 4;
        }

        std::cout << "Saved " << display << " to " << *output << " ("
                  << count_commands(cli.root) << " commands)\n";
    } else if (parsed.value.has_flag("--tree")) {
        std::cout << TreeRenderer(tree_options).render(cli);
    } else {
        std::cout << SectionRenderer(section_options).render(cli);
    }

    if (max_depth == 0 && !cli.root.subcommands.empty() &&
        !parsed.value.has_flag("--verbose")) {
        std::cerr << "note: direct commands listed but not explored; use "
                     "--max-depth N to explore deeper\n";
    }

    if (parsed.value.has_flag("--verbose")) {
        if (cli.executable_path.has_value())
            std::cout << "executable: " << *cli.executable_path << '\n';

        if (!target.command_path.empty())
            std::cout << "command: " << display << '\n';

        if (cli.version.has_value())
            std::cout << "version: " << *cli.version << '\n';

        std::cout << "mode: " << mode << '\n';
    }

    if (!cli.root.explored) {
        std::cerr << "error: could not discover help for " << display << '\n';
        return 3;
    }

    return 0;
}

int run_tree(const std::vector<std::string>& args) {
    ArgumentParser parser(
        {"--depth"},
        {
            "--ascii",
            "--descriptions",
            "--status",
            "--options",
            "--color",
            "-h",
            "--help",
        }
    );

    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.has_flag("--help") || parsed.value.has_flag("-h")) {
        std::cout << "Usage: clintrospect tree <file.json> [options]\n";
        return 0;
    }

    if (parsed.value.positionals.empty()) {
        std::cerr << "error: tree requires a JSON file\n";
        return 2;
    }

    TreeOptions options;
    options.ascii = parsed.value.has_flag("--ascii");
    options.show_descriptions = parsed.value.has_flag("--descriptions");
    options.show_status = parsed.value.has_flag("--status");
    options.show_option_counts = parsed.value.has_flag("--options");
    options.color = parsed.value.has_flag("--color");

    if (!parse_size(parsed.value.value("--depth"), options.max_depth)) {
        std::cerr << "error: invalid --depth value\n";
        return 2;
    }

    const auto loaded = load_cli(parsed.value.positionals.front());

    if (!loaded.ok()) {
        std::cerr << "error: " << loaded.error.message << '\n';
        return 4;
    }

    std::cout << TreeRenderer(options).render(loaded.value);
    return 0;
}

int run_show(const std::vector<std::string>& args) {
    ArgumentParser parser({}, {"-h", "--help"});
    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.positionals.empty()) {
        std::cerr << "error: show requires a JSON file\n";
        return 2;
    }

    const auto loaded = load_cli(parsed.value.positionals.front());

    if (!loaded.ok()) {
        std::cerr << "error: " << loaded.error.message << '\n';
        return 4;
    }

    const std::vector<std::string> path(
        parsed.value.positionals.begin() + 1,
        parsed.value.positionals.end()
    );

    const QueryEngine query(loaded.value);
    const auto found = query.find_command(path);

    if (!found.ok()) {
        std::cerr << "error: " << found.error.message << '\n';
        return 3;
    }

    std::cout << CommandRenderer{}.render(*found.value);
    return 0;
}

int run_search(const std::vector<std::string>& args) {
    ArgumentParser parser({}, {"--prefix", "-h", "--help"});
    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.positionals.size() < 2) {
        std::cerr << "error: search requires a JSON file and a query\n";
        return 2;
    }

    const auto loaded = load_cli(parsed.value.positionals.front());

    if (!loaded.ok()) {
        std::cerr << "error: " << loaded.error.message << '\n';
        return 4;
    }

    const std::vector<std::string> query_parts(
        parsed.value.positionals.begin() + 1,
        parsed.value.positionals.end()
    );
    const std::string query = join(query_parts);
    const bool prefix = parsed.value.has_flag("--prefix");

    const QueryEngine engine(loaded.value);
    const auto commands = engine.search_commands(query, prefix);
    const auto options = engine.search_options(query, prefix);

    if (commands.empty() && options.empty()) {
        std::cout << "No matches for '" << query << "'\n";
        return 0;
    }

    if (!commands.empty()) {
        std::cout << "Commands:\n";

        for (const auto& match : commands)
            std::cout << "  " << join(match.path) << '\n';
    }

    if (!options.empty()) {
        if (!commands.empty())
            std::cout << '\n';

        std::cout << "Options:\n";

        for (const auto& match : options) {
            std::cout << "  " << join(match.command_path) << " "
                      << option_signature(*match.option);

            if (!match.option->description.empty())
                std::cout << "  " << match.option->description;

            std::cout << '\n';
        }
    }

    return 0;
}

int run_options(const std::vector<std::string>& args) {
    ArgumentParser parser({}, {"-h", "--help"});
    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.positionals.empty()) {
        std::cerr << "error: options requires a JSON file\n";
        return 2;
    }

    const auto loaded = load_cli(parsed.value.positionals.front());

    if (!loaded.ok()) {
        std::cerr << "error: " << loaded.error.message << '\n';
        return 4;
    }

    const std::vector<std::string> path(
        parsed.value.positionals.begin() + 1,
        parsed.value.positionals.end()
    );

    const QueryEngine query(loaded.value);
    const auto found = query.find_command(path);

    if (!found.ok()) {
        std::cerr << "error: " << found.error.message << '\n';
        return 3;
    }

    const std::string rendered = CommandRenderer{}.render_options(*found.value);

    if (rendered.empty()) {
        std::cout << "No options for " << join(found.value->command_path)
                  << '\n';
        return 0;
    }

    std::cout << rendered;
    return 0;
}

int run_export(const std::vector<std::string>& args) {
    ArgumentParser parser({"--output", "-o"}, {"-h", "--help"});
    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.positionals.empty()) {
        std::cerr << "error: export requires a JSON file\n";
        return 2;
    }

    const auto output = parsed.value.value("--output").has_value()
                            ? parsed.value.value("--output")
                            : parsed.value.value("-o");

    if (!output.has_value()) {
        std::cerr << "error: export requires --output FILE\n";
        return 2;
    }

    const auto loaded = load_cli(parsed.value.positionals.front());

    if (!loaded.ok()) {
        std::cerr << "error: " << loaded.error.message << '\n';
        return 4;
    }

    JsonStorage storage;
    const auto error = storage.save(loaded.value, *output);

    if (error) {
        std::cerr << "error: " << error.message << '\n';
        return 4;
    }

    std::cout << "Exported to " << *output << '\n';
    return 0;
}

int run_validate(const std::vector<std::string>& args) {
    ArgumentParser parser({}, {"-h", "--help"});
    const auto parsed = parser.parse(args);

    if (!parsed.ok()) {
        std::cerr << "error: " << parsed.error.message << '\n';
        return 2;
    }

    if (parsed.value.positionals.empty()) {
        std::cerr << "error: validate requires a JSON file\n";
        return 2;
    }

    const std::string path = parsed.value.positionals.front();
    JsonStorage storage;
    const auto error = storage.validate(path);

    if (error) {
        std::cerr << "invalid: " << error.message << '\n';
        return 4;
    }

    std::cout << "OK: " << path << " is valid\n";
    return 0;
}

} // namespace

int run(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);

    if (args.empty()) {
        print_usage(std::cerr);
        return 1;
    }

    const std::string command = args.front();
    const std::vector<std::string> rest(args.begin() + 1, args.end());

    if (command == "help" || command == "--help" || command == "-h") {
        print_usage(std::cout);
        return 0;
    }

    if (command == "version" || command == "--version") {
        std::cout << "clintrospect 0.1\n";
        return 0;
    }

    if (command == "inspect")
        return run_inspect(rest);

    if (command == "tree")
        return run_tree(rest);

    if (command == "show")
        return run_show(rest);

    if (command == "search")
        return run_search(rest);

    if (command == "options")
        return run_options(rest);

    if (command == "export")
        return run_export(rest);

    if (command == "validate")
        return run_validate(rest);

    std::cerr << "Unknown command: " << command << "\n\n";
    print_usage(std::cerr);
    return 2;
}

} // namespace clintrospect::cli
