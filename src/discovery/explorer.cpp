#include "clintrospect/discovery/explorer.hpp"

#include "clintrospect/core/types.hpp"
#include "clintrospect/parser/text_utils.hpp"

#include <string>
#include <utility>
#include <vector>

namespace clintrospect {
namespace {

std::string join_path(const std::vector<std::string>& path) {
    std::string key;

    for (const auto& part : path) {
        if (!key.empty())
            key.push_back('/');

        key += part;
    }

    return key;
}

std::string probe_output(const ProcessResult& result) {
    if (!result.stdout_data.empty())
        return result.stdout_data;

    return result.stderr_data;
}

std::string first_line(const std::string& text) {
    const auto newline = text.find('\n');
    return parser::trim(std::string_view(text).substr(0, newline));
}

std::string probe_name(const std::vector<std::string>& probe) {
    std::string name;

    for (const auto& part : probe) {
        if (!name.empty())
            name.push_back(' ');

        name += part;
    }

    return name;
}

} // namespace

Explorer::Explorer(
    ProcessRunner& runner,
    const parser::HelpParser& help_parser,
    ExplorationPolicy policy
)
    : runner_(runner), help_parser_(help_parser), policy_(std::move(policy)) {
}

CLI Explorer::explore(const std::string& executable) {
    ExplorationContext context(policy_);
    return explore(executable, context);
}

CLI Explorer::explore(
    const std::string& executable,
    ExplorationContext& context
) {
    return explore_path(executable, {}, context);
}

CLI Explorer::explore_path(
    const std::string& executable,
    const std::vector<std::string>& command_path
) {
    ExplorationContext context(policy_);
    return explore_path(executable, command_path, context);
}

CLI Explorer::explore_path(
    const std::string& executable,
    const std::vector<std::string>& command_path,
    ExplorationContext& context
) {
    CLI cli;
    cli.executable = executable;
    cli.schema_version = kSchemaVersion;
    cli.root.name =
        command_path.empty() ? executable : command_path.back();

    std::vector<std::string> path{executable};
    path.insert(path.end(), command_path.begin(), command_path.end());
    cli.root.command_path = path;

    discover_version(cli, context);

    explore_command(cli.root, executable, path, 0, context);

    cli.discovery.status = cli.root.explored
                               ? DiscoveryStatus::Discovered
                               : DiscoveryStatus::Failed;
    cli.discovery.provenance = Provenance::Help;
    cli.discovery.confidence = cli.root.discovery.confidence;

    for (const auto& diagnostic : context.diagnostics())
        cli.discovery.diagnostics.push_back(diagnostic);

    return cli;
}

void Explorer::discover_version(CLI& cli, ExplorationContext& context) {
    if (!policy_.inspect_version)
        return;

    for (const auto& probe : policy_.version_probes) {
        if (context.cancelled() || context.time_exhausted())
            return;

        const ProcessResult result = runner_.run(cli.executable, probe);

        if (result.spawn_error || result.timed_out)
            continue;

        const std::string output = first_line(probe_output(result));

        if (output.empty())
            continue;

        cli.version = output;
        cli.discovery.status = DiscoveryStatus::Discovered;
        cli.discovery.provenance = Provenance::StaticProbe;
        cli.discovery.confidence = 1.0;

        return;
    }
}

void Explorer::explore_command(
    Command& command,
    const std::string& executable,
    const std::vector<std::string>& path,
    std::size_t depth,
    ExplorationContext& context
) {
    command.command_path = path;

    if (!context.can_explore(depth)) {
        command.exploration_status = ExplorationStatus::NotExplored;

        if (context.cancelled())
            command.discovery.diagnostics.push_back("not explored: cancelled");
        else if (context.time_exhausted())
            command.discovery.diagnostics.push_back(
                "not explored: time budget exhausted"
            );
        else if (depth > context.policy().max_depth)
            command.discovery.diagnostics.push_back(
                "not explored: maximum depth reached"
            );
        else
            command.discovery.diagnostics.push_back(
                "not explored: maximum command count reached"
            );

        return;
    }

    const std::string key = join_path(path);

    if (!context.visit(key))
        return;

    context.mark_explored();

    // Arguments for probes exclude the executable, which is argv[0].
    const std::vector<std::string> command_arguments(path.begin() + 1, path.end());

    parser::ParseResult parsed;
    bool have_help = false;
    std::vector<std::string> probe_diagnostics;

    for (const auto& probe : context.policy().help_probes) {
        if (context.cancelled() || context.time_exhausted())
            break;

        std::vector<std::string> arguments = command_arguments;
        arguments.insert(arguments.end(), probe.begin(), probe.end());

        const ProcessResult result = runner_.run(executable, arguments);

        if (result.spawn_error) {
            probe_diagnostics.push_back(
                "help probe '" + probe_name(probe) +
                "' failed to spawn: " + result.error_message
            );
            continue;
        }

        if (result.timed_out) {
            probe_diagnostics.push_back(
                "help probe '" + probe_name(probe) + "' timed out"
            );
            continue;
        }

        const std::string output = probe_output(result);

        if (parser::trim(output).empty()) {
            probe_diagnostics.push_back(
                "help probe '" + probe_name(probe) + "' produced no output"
            );
            continue;
        }

        auto candidate = help_parser_.parse(command.name, output);

        if (candidate.recognized_help ||
            !context.policy().require_recognized_help) {
            parsed = std::move(candidate);
            have_help = true;
            break;
        }

        probe_diagnostics.push_back(
            "help probe '" + probe_name(probe) +
            "' output was not recognized as help"
        );
    }

    if (!have_help) {
        command.has_help = false;
        command.explored = false;

        if (context.cancelled() || context.time_exhausted()) {
            command.exploration_status = ExplorationStatus::NotExplored;
        } else {
            command.exploration_status = ExplorationStatus::Failed;
            command.discovery.status = DiscoveryStatus::Failed;
            command.discovery.provenance = Provenance::Help;
            context.mark_failed();
        }

        command.discovery.diagnostics = std::move(probe_diagnostics);
        return;
    }

    command.description = std::move(parsed.command.description);
    command.usage = std::move(parsed.command.usage);
    command.options = std::move(parsed.command.options);
    command.global_options = std::move(parsed.command.global_options);
    command.arguments = std::move(parsed.command.arguments);
    command.examples = std::move(parsed.command.examples);
    command.subcommands = std::move(parsed.command.subcommands);
    command.sections = std::move(parsed.command.sections);

    command.has_help = true;
    command.explored = true;
    command.exploration_status = ExplorationStatus::Explored;
    command.discovery = std::move(parsed.command.discovery);

    bool any_child_failed = false;

    for (auto& child : command.subcommands) {
        auto child_path = path;
        child_path.push_back(child.name);

        explore_command(child, executable, child_path, depth + 1, context);

        if (child.exploration_status == ExplorationStatus::Failed)
            any_child_failed = true;
    }

    if (any_child_failed)
        command.exploration_status = ExplorationStatus::Partial;
}

} // namespace clintrospect
