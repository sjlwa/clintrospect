#include "clintrospect/query/command_label.hpp"

#include "clintrospect/core/types.hpp"

#include <string>

namespace clintrospect {
namespace {

constexpr const char* kAnsiReset = "\033[0m";
constexpr const char* kAnsiGreen = "\033[32m";
constexpr const char* kAnsiYellow = "\033[33m";
constexpr const char* kAnsiRed = "\033[31m";

} // namespace

std::string command_label(
    const Command& command,
    const CommandLabelOptions& options
) {
    std::string result = command.name;

    if (options.show_option_counts) {
        const std::size_t count =
            command.options.size() + command.global_options.size();
        result += " (" + std::to_string(count) + " options)";
    }

    if (options.show_status) {
        switch (command.exploration_status) {
        case ExplorationStatus::Explored:
            break;
        case ExplorationStatus::Partial:
            result += " [partial]";
            break;
        case ExplorationStatus::Failed:
            result += " [failed]";
            break;
        case ExplorationStatus::NotExplored:
            result += " [not explored]";
            break;
        }
    }

    if (options.show_descriptions && !command.description.empty())
        result += " - " + command.description;

    if (options.color) {
        const char* color = kAnsiGreen;

        if (command.exploration_status == ExplorationStatus::Failed)
            color = kAnsiRed;
        else if (command.exploration_status == ExplorationStatus::Partial)
            color = kAnsiYellow;
        else if (!command.explored)
            color = kAnsiYellow;

        return std::string(color) + result + kAnsiReset;
    }

    return result;
}

} // namespace clintrospect
