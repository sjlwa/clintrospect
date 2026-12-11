#include "clintrospect/discovery/exploration_context.hpp"

#include <utility>

namespace clintrospect {
namespace {

using Clock = std::chrono::steady_clock;

} // namespace

ExplorationContext::ExplorationContext(ExplorationPolicy policy)
    : policy_(std::move(policy)), start_(Clock::now()) {
    if (policy_.time_budget.count() > 0) {
        deadline_ = start_ + policy_.time_budget;
        has_deadline_ = true;
    }
}

bool ExplorationContext::visit(const std::string& key) {
    return visited_.insert(key).second;
}

void ExplorationContext::mark_explored() {
    ++explored_;
}

void ExplorationContext::mark_failed() {
    ++failed_;
}

void ExplorationContext::request_cancel() {
    cancelled_ = true;
}

void ExplorationContext::add_diagnostic(std::string message) {
    diagnostics_.push_back(std::move(message));
}

bool ExplorationContext::cancelled() const {
    return cancelled_;
}

bool ExplorationContext::time_exhausted() const {
    return has_deadline_ && Clock::now() >= deadline_;
}

bool ExplorationContext::can_explore(std::size_t depth) const {
    if (cancelled_ || time_exhausted())
        return false;

    if (depth > policy_.max_depth)
        return false;

    if (explored_ >= policy_.max_commands)
        return false;

    return true;
}

std::size_t ExplorationContext::explored() const {
    return explored_;
}

std::size_t ExplorationContext::failed() const {
    return failed_;
}

std::size_t ExplorationContext::visited_count() const {
    return visited_.size();
}

const ExplorationPolicy& ExplorationContext::policy() const {
    return policy_;
}

const std::vector<std::string>& ExplorationContext::diagnostics() const {
    return diagnostics_;
}

} // namespace clintrospect
