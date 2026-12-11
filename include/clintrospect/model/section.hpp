#pragma once

#include <string>
#include <vector>

namespace clintrospect {

// The semantic role a help block appears to play. Titles are preserved
// separately, so this is only a hint derived from the block contents.
enum class SectionKind {
    Unknown,
    Usage,
    Description,
    Context,
    Commands,
    Options,
    Arguments,
    Examples,
    EnvironmentVariables,
    Other
};

enum class SectionEntryKind {
    Text,
    Command,
    Option,
    Argument,
    Example,
    EnvironmentVariable
};

// A typed summary of one entry inside a help section. The complete typed
// records live on Command (options, arguments, subcommands, examples); this
// keeps the original section ordering and raw text for presentation without
// duplicating whole command subtrees.
struct SectionEntry {
    SectionEntryKind kind = SectionEntryKind::Text;
    std::string label;
    std::string description;
    bool global = false;
    std::vector<std::string> lines;
};

struct CommandSection {
    std::string title;
    SectionKind kind = SectionKind::Unknown;
    std::vector<SectionEntry> entries;
};

} // namespace clintrospect
