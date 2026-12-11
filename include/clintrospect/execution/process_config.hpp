#pragma once

#include <chrono>
#include <cstddef>

namespace clintrospect {

// Limits and timings applied to a single process execution. All output limits
// are enforced independently per stream and in aggregate.
struct ProcessConfig {
    std::chrono::milliseconds timeout{5000};

    std::size_t max_stdout = 1024 * 1024;
    std::size_t max_stderr = 1024 * 1024;
    std::size_t max_total_output = 2 * 1024 * 1024;

    std::chrono::milliseconds termination_grace{250};
};

} // namespace clintrospect
