#pragma once

namespace clintrospect {

// Best-effort classification of a value. Unknown is used whenever the
// underlying CLI does not provide enough information to classify it.
enum class ValueType {
    Unknown,
    String,
    Integer,
    Boolean,
    Choice,
    Path
};

// Whether a capability was actually observed, inferred, or not available.
enum class DiscoveryStatus {
    Unavailable,
    Discovered,
    Inferred,
    Unsupported,
    Failed
};

// Where a piece of information came from.
enum class Provenance {
    Unknown,
    Help,
    StaticProbe,
    Dynamic,
    Adapter,
    Inference
};

// Whether an option applies only to its command or is inherited globally.
enum class OptionScope {
    Local,
    Global
};

// How far exploration of a command progressed.
enum class ExplorationStatus {
    NotExplored,
    Explored,
    Partial,
    Failed
};

} // namespace clintrospect
