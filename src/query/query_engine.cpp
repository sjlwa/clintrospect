#include "clintrospect/query/query_engine.hpp"

#include "clintrospect/query/command_search.hpp"

#include <string>
#include <utility>
#include <vector>

namespace clintrospect {
namespace {

std::vector<std::string> child_path(
    const std::vector<std::string>& path,
    const std::string& name
) {
    auto result = path;
    result.push_back(name);
    return result;
}

bool option_matches(const Option& option, const std::string& query) {
    if (option.long_name.has_value() && *option.long_name == query)
        return true;

    if (option.short_name.has_value() && *option.short_name == query)
        return true;

    return false;
}

} // namespace

QueryEngine::QueryEngine(const CLI& cli) : cli_(cli) {
}

const CLI& QueryEngine::cli() const {
    return cli_;
}

std::vector<std::string> QueryEngine::normalize_path(
    const std::vector<std::string>& path
) const {
    if (path.empty())
        return {};

    std::vector<std::string> normalized = path;

    if ((!cli_.executable.empty() && normalized.front() == cli_.executable) ||
        (!cli_.root.name.empty() && normalized.front() == cli_.root.name)) {
        normalized.erase(normalized.begin());
    }

    return normalized;
}

Result<const Command*> QueryEngine::find_command(
    const std::vector<std::string>& path
) const {
    Result<const Command*> result;

    const auto normalized = normalize_path(path);
    const Command* current = &cli_.root;

    for (const auto& name : normalized) {
        const Command* next = nullptr;

        for (const auto& child : current->subcommands) {
            if (child.name == name) {
                next = &child;
                break;
            }
        }

        if (next == nullptr) {
            result.error = make_error(
                ErrorCode::NotFound,
                "command not found: " + name
            );
            return result;
        }

        current = next;
    }

    result.value = current;
    return result;
}

const Command* QueryEngine::find_by_name(
    const Command& command,
    const std::string& name
) const {
    if (command.name == name)
        return &command;

    for (const auto& child : command.subcommands) {
        if (const Command* found = find_by_name(child, name); found != nullptr)
            return found;
    }

    return nullptr;
}

const Command* QueryEngine::find_command_by_name(const std::string& name) const {
    return find_by_name(cli_.root, name);
}

std::optional<const Option*> QueryEngine::find_option(
    const std::vector<std::string>& path,
    const std::string& option
) const {
    const auto command = find_command(path);

    if (!command.ok())
        return std::nullopt;

    for (const auto& candidate : command.value->options) {
        if (option_matches(candidate, option))
            return &candidate;
    }

    for (const auto& candidate : command.value->global_options) {
        if (option_matches(candidate, option))
            return &candidate;
    }

    return std::nullopt;
}

void QueryEngine::collect_commands(
    const Command& command,
    const std::vector<std::string>& path,
    const std::string& query,
    bool prefix_only,
    std::vector<CommandMatch>& matches
) const {
    if (search::text_matches(command.name, query, prefix_only))
        matches.push_back(CommandMatch{path, &command});

    for (const auto& child : command.subcommands)
        collect_commands(
            child,
            child_path(path, child.name),
            query,
            prefix_only,
            matches
        );
}

std::vector<CommandMatch> QueryEngine::search_commands(
    const std::string& query,
    bool prefix_only
) const {
    std::vector<CommandMatch> matches;
    const std::vector<std::string> root_path{
        cli_.executable.empty() ? cli_.root.name : cli_.executable
    };

    collect_commands(cli_.root, root_path, query, prefix_only, matches);

    return matches;
}

void QueryEngine::collect_options(
    const Command& command,
    const std::vector<std::string>& path,
    const std::string& query,
    bool prefix_only,
    std::vector<OptionMatch>& matches
) const {
    for (const auto& option : command.options) {
        const bool matches_name =
            (option.long_name.has_value() &&
             search::text_matches(*option.long_name, query, prefix_only)) ||
            (option.short_name.has_value() &&
             search::text_matches(*option.short_name, query, prefix_only));

        if (matches_name)
            matches.push_back(OptionMatch{path, &option, false});
    }

    for (const auto& option : command.global_options) {
        const bool matches_name =
            (option.long_name.has_value() &&
             search::text_matches(*option.long_name, query, prefix_only)) ||
            (option.short_name.has_value() &&
             search::text_matches(*option.short_name, query, prefix_only));

        if (matches_name)
            matches.push_back(OptionMatch{path, &option, true});
    }

    for (const auto& child : command.subcommands)
        collect_options(
            child,
            child_path(path, child.name),
            query,
            prefix_only,
            matches
        );
}

std::vector<OptionMatch> QueryEngine::search_options(
    const std::string& query,
    bool prefix_only
) const {
    std::vector<OptionMatch> matches;
    const std::vector<std::string> root_path{
        cli_.executable.empty() ? cli_.root.name : cli_.executable
    };

    collect_options(cli_.root, root_path, query, prefix_only, matches);

    return matches;
}

Result<std::vector<const Command*>> QueryEngine::get_subcommands(
    const std::vector<std::string>& path
) const {
    Result<std::vector<const Command*>> result;

    const auto command = find_command(path);

    if (!command.ok()) {
        result.error = command.error;
        return result;
    }

    for (const auto& child : command.value->subcommands)
        result.value.push_back(&child);

    return result;
}

Result<std::vector<std::string>> QueryEngine::get_command_path(
    const std::vector<std::string>& path
) const {
    Result<std::vector<std::string>> result;

    const auto command = find_command(path);

    if (!command.ok()) {
        result.error = command.error;
        return result;
    }

    if (!command.value->command_path.empty()) {
        result.value = command.value->command_path;
        return result;
    }

    result.value = normalize_path(path);

    if (result.value.empty() && !cli_.executable.empty())
        result.value.push_back(cli_.executable);

    return result;
}

std::vector<OptionMatch> QueryEngine::get_global_options(
    const std::vector<std::string>& path
) const {
    std::vector<OptionMatch> matches;

    const auto command = find_command(path);

    if (!command.ok())
        return matches;

    const std::vector<std::string> command_path = command.value->command_path;

    for (const auto& option : command.value->global_options)
        matches.push_back(OptionMatch{command_path, &option, true});

    for (const auto& option : command.value->options) {
        if (option.scope == OptionScope::Global)
            matches.push_back(OptionMatch{command_path, &option, true});
    }

    return matches;
}

} // namespace clintrospect
