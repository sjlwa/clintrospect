#pragma once

#include "clintrospect/core/errors.hpp"
#include "clintrospect/model/cli.hpp"
#include "clintrospect/query/command_search.hpp"

#include <optional>
#include <string>
#include <vector>

namespace clintrospect {

// Read-only lookups over a loaded CLI model. Returned pointers refer to the
// model owned by the CLI passed to the constructor.
class QueryEngine {
public:
    explicit QueryEngine(const CLI& cli);

    const CLI& cli() const;

    Result<const Command*> find_command(
        const std::vector<std::string>& path
    ) const;

    const Command* find_command_by_name(const std::string& name) const;

    std::optional<const Option*> find_option(
        const std::vector<std::string>& path,
        const std::string& option
    ) const;

    std::vector<CommandMatch> search_commands(
        const std::string& query,
        bool prefix_only = false
    ) const;

    std::vector<OptionMatch> search_options(
        const std::string& query,
        bool prefix_only = false
    ) const;

    Result<std::vector<const Command*>> get_subcommands(
        const std::vector<std::string>& path
    ) const;

    Result<std::vector<std::string>> get_command_path(
        const std::vector<std::string>& path
    ) const;

    std::vector<OptionMatch> get_global_options(
        const std::vector<std::string>& path = {}
    ) const;

private:
    std::vector<std::string> normalize_path(
        const std::vector<std::string>& path
    ) const;

    const Command* find_by_name(const Command& command, const std::string& name)
        const;

    void collect_commands(
        const Command& command,
        const std::vector<std::string>& path,
        const std::string& query,
        bool prefix_only,
        std::vector<CommandMatch>& matches
    ) const;

    void collect_options(
        const Command& command,
        const std::vector<std::string>& path,
        const std::string& query,
        bool prefix_only,
        std::vector<OptionMatch>& matches
    ) const;

    const CLI& cli_;
};

} // namespace clintrospect
