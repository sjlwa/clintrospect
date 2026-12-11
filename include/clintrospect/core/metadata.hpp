#pragma once

#include "clintrospect/core/types.hpp"

#include <optional>
#include <string>
#include <vector>

namespace clintrospect {

inline constexpr int kSchemaVersion = 1;

// Provenance and confidence attached to discovered information. Confidence is
// expressed in the range [0.0, 1.0]; 0.0 means "unknown".
struct DiscoveryMetadata {
    DiscoveryStatus status = DiscoveryStatus::Unavailable;
    Provenance provenance = Provenance::Unknown;
    double confidence = 0.0;
    std::optional<std::string> source;
    std::vector<std::string> diagnostics;
};

} // namespace clintrospect
