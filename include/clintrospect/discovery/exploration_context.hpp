#pragma once

#include "clintrospect/discovery/exploration_policy.hpp"

#include <chrono>
#include <cstddef>
#include <set>
#include <string>
#include <vector>

namespace clintrospect {

// Mutable state shared across one exploration run: visited paths, counts,
// cancellation, time budget, and diagnostics.
class ExplorationContext {
public:
    explicit ExplorationContext(ExplorationPolicy policy = {});

    // Returns false when the key was already visited (loop prevention).
    bool visit(const std::string& key);

    void mark_explored();
    void mark_failed();

    void request_cancel();
    void add_diagnostic(std::string message);

    bool cancelled() const;
    bool time_exhausted() const;

    // True when another command may be explored at the given depth.
    bool can_explore(std::size_t depth) const;

    std::size_t explored() const;
    std::size_t failed() const;
    std::size_t visited_count() const;

    const ExplorationPolicy& policy() const;
    const std::vector<std::string>& diagnostics() const;

private:
    ExplorationPolicy policy_;
    std::set<std::string> visited_;

    std::size_t explored_ = 0;
    std::size_t failed_ = 0;

    bool cancelled_ = false;

    std::chrono::steady_clock::time_point start_;
    std::chrono::steady_clock::time_point deadline_;
    bool has_deadline_ = false;

    std::vector<std::string> diagnostics_;
};

} // namespace clintrospect
