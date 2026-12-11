#pragma once

#include "clintrospect/execution/process_config.hpp"

#include <string>
#include <vector>

namespace clintrospect {

struct ProcessResult {
    int exit_code = -1;

    std::string stdout_data;
    std::string stderr_data;

    bool timed_out = false;
    bool output_limited = false;
    bool spawn_error = false;

    std::string error_message;
};

// Platform-independent process execution interface. Implementations must never
// invoke a shell; arguments are passed verbatim as separate strings.
class ProcessRunner {
public:
    virtual ~ProcessRunner() = default;

    virtual ProcessResult run(
        const std::string& executable,
        const std::vector<std::string>& arguments
    ) = 0;
};

// POSIX (Linux) backend using posix_spawnp, pipes, poll and process groups.
class PosixProcessRunner final : public ProcessRunner {
public:
    explicit PosixProcessRunner(ProcessConfig config = {});

    ProcessResult run(
        const std::string& executable,
        const std::vector<std::string>& arguments
    ) override;

private:
    ProcessConfig config_;
};

} // namespace clintrospect
