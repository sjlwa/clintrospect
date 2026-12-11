#include "clintrospect/execution/process_runner.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <utility>

extern char** environ;

namespace clintrospect {
namespace {

using Clock = std::chrono::steady_clock;

struct Pipe {
    int read_fd = -1;
    int write_fd = -1;
};

void close_fd(int& fd) {
    if (fd >= 0) {
        ::close(fd);
        fd = -1;
    }
}

bool create_pipe(Pipe& pipe) {
    int fds[2];

    if (::pipe2(fds, O_CLOEXEC) == -1)
        return false;

    pipe.read_fd = fds[0];
    pipe.write_fd = fds[1];

    return true;
}

bool set_nonblocking(int fd) {
    const int flags = ::fcntl(fd, F_GETFL);

    if (flags == -1)
        return false;

    return ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) != -1;
}

void close_pipe(Pipe& pipe) {
    close_fd(pipe.read_fd);
    close_fd(pipe.write_fd);
}

void append_output(
    std::string& destination,
    const char* data,
    std::size_t size,
    std::size_t stream_limit,
    std::size_t& total,
    std::size_t total_limit,
    bool& limited
) {
    const auto stream_available =
        destination.size() < stream_limit
            ? stream_limit - destination.size()
            : 0;

    const auto total_available =
        total < total_limit ? total_limit - total : 0;

    const auto accepted = std::min({size, stream_available, total_available});

    if (accepted > 0) {
        destination.append(data, accepted);
        total += accepted;
    }

    if (accepted != size)
        limited = true;
}

void drain(
    int& fd,
    std::string& destination,
    std::size_t stream_limit,
    std::size_t& total,
    std::size_t total_limit,
    bool& limited
) {
    std::array<char, 8192> buffer{};

    while (fd >= 0) {
        const ssize_t n = ::read(fd, buffer.data(), buffer.size());

        if (n > 0) {
            append_output(
                destination,
                buffer.data(),
                static_cast<std::size_t>(n),
                stream_limit,
                total,
                total_limit,
                limited
            );

            continue;
        }

        if (n == 0) {
            close_fd(fd);
            return;
        }

        if (errno == EINTR)
            continue;

        if (errno == EAGAIN || errno == EWOULDBLOCK)
            return;

        close_fd(fd);
        return;
    }
}

} // namespace

PosixProcessRunner::PosixProcessRunner(ProcessConfig config)
    : config_(std::move(config)) {
}

ProcessResult PosixProcessRunner::run(
    const std::string& executable,
    const std::vector<std::string>& arguments
) {
    ProcessResult result;

    if (executable.empty()) {
        result.spawn_error = true;
        result.error_message = "Empty executable";
        return result;
    }

    Pipe out;
    Pipe err;

    if (!create_pipe(out) || !create_pipe(err)) {
        result.spawn_error = true;
        result.error_message = std::string("pipe2: ") + std::strerror(errno);

        close_pipe(out);
        close_pipe(err);

        return result;
    }

    // Build argv before spawning.
    std::vector<char*> argv;
    argv.reserve(arguments.size() + 2);
    argv.push_back(const_cast<char*>(executable.c_str()));

    for (const auto& arg : arguments)
        argv.push_back(const_cast<char*>(arg.c_str()));

    argv.push_back(nullptr);

    posix_spawn_file_actions_t actions;
    posix_spawnattr_t attributes;

    int rc = ::posix_spawn_file_actions_init(&actions);

    if (rc != 0) {
        result.spawn_error = true;
        result.error_message =
            std::string("spawn actions: ") + std::strerror(rc);

        close_pipe(out);
        close_pipe(err);
        return result;
    }

    rc = ::posix_spawnattr_init(&attributes);

    if (rc != 0) {
        result.spawn_error = true;
        result.error_message =
            std::string("spawn attributes: ") + std::strerror(rc);

        ::posix_spawn_file_actions_destroy(&actions);

        close_pipe(out);
        close_pipe(err);
        return result;
    }

    auto add_action = [&](int error) {
        if (error == 0)
            return true;

        rc = error;
        return false;
    };

    bool configured =
        add_action(
            ::posix_spawn_file_actions_adddup2(
                &actions, out.write_fd, STDOUT_FILENO
            )
        ) &&
        add_action(
            ::posix_spawn_file_actions_adddup2(
                &actions, err.write_fd, STDERR_FILENO
            )
        ) &&
        add_action(
            ::posix_spawn_file_actions_addclose(&actions, out.read_fd)
        ) &&
        add_action(
            ::posix_spawn_file_actions_addclose(&actions, err.read_fd)
        ) &&
        add_action(
            ::posix_spawn_file_actions_addclose(&actions, out.write_fd)
        ) &&
        add_action(
            ::posix_spawn_file_actions_addclose(&actions, err.write_fd)
        );

    if (configured) {
        rc = ::posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
        configured = rc == 0;
    }

    if (configured) {
        rc = ::posix_spawnattr_setpgroup(&attributes, 0);
        configured = rc == 0;
    }

    if (!configured) {
        result.spawn_error = true;
        result.error_message =
            std::string("spawn configuration: ") + std::strerror(rc);

        ::posix_spawnattr_destroy(&attributes);
        ::posix_spawn_file_actions_destroy(&actions);

        close_pipe(out);
        close_pipe(err);

        return result;
    }

    pid_t pid = -1;

    rc = ::posix_spawnp(
        &pid,
        executable.c_str(),
        &actions,
        &attributes,
        argv.data(),
        environ
    );

    ::posix_spawnattr_destroy(&attributes);
    ::posix_spawn_file_actions_destroy(&actions);

    close_fd(out.write_fd);
    close_fd(err.write_fd);

    if (rc != 0) {
        result.spawn_error = true;
        result.error_message =
            std::string("posix_spawnp: ") + std::strerror(rc);

        close_pipe(out);
        close_pipe(err);

        return result;
    }

    if (!set_nonblocking(out.read_fd) || !set_nonblocking(err.read_fd)) {
        result.error_message = std::string("fcntl: ") + std::strerror(errno);

        ::kill(-pid, SIGKILL);

        int status;
        while (::waitpid(pid, &status, 0) == -1 && errno == EINTR) {
        }

        close_pipe(out);
        close_pipe(err);

        return result;
    }

    const auto deadline = Clock::now() + config_.timeout;

    bool exited = false;
    bool terminating = false;
    bool killed = false;

    auto termination_time = Clock::time_point{};

    int status = 0;
    std::size_t total_output = 0;

    while (!exited || out.read_fd >= 0 || err.read_fd >= 0) {
        const auto now = Clock::now();

        // Timeout applies to both the process and pipe draining.
        if (!terminating && now >= deadline) {
            result.timed_out = true;

            ::kill(-pid, SIGTERM);

            terminating = true;
            termination_time = now;
        }

        if (terminating && !killed &&
            now - termination_time >= config_.termination_grace) {
            ::kill(-pid, SIGKILL);
            killed = true;
        }

        if (!exited) {
            const pid_t waited = ::waitpid(pid, &status, WNOHANG);

            if (waited == pid) {
                exited = true;
            } else if (waited == -1 && errno != EINTR) {
                result.error_message =
                    std::string("waitpid: ") + std::strerror(errno);

                ::kill(-pid, SIGKILL);
                exited = true;
            }
        }

        struct pollfd fds[2];
        nfds_t count = 0;

        if (out.read_fd >= 0)
            fds[count++] = {out.read_fd, POLLIN | POLLHUP, 0};

        if (err.read_fd >= 0)
            fds[count++] = {err.read_fd, POLLIN | POLLHUP, 0};

        if (count > 0) {
            int wait_ms = 50;

            if (!terminating) {
                const auto remaining =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        deadline - Clock::now()
                    )
                        .count();

                wait_ms = static_cast<int>(
                    std::clamp<long long>(remaining, 0, 50)
                );
            }

            const int poll_result = ::poll(fds, count, wait_ms);

            if (poll_result == -1 && errno != EINTR) {
                result.error_message =
                    std::string("poll: ") + std::strerror(errno);

                ::kill(-pid, SIGKILL);
                terminating = true;
                termination_time = Clock::now();
            }
        }

        drain(
            out.read_fd,
            result.stdout_data,
            config_.max_stdout,
            total_output,
            config_.max_total_output,
            result.output_limited
        );

        drain(
            err.read_fd,
            result.stderr_data,
            config_.max_stderr,
            total_output,
            config_.max_total_output,
            result.output_limited
        );
    }

    if (!exited) {
        while (::waitpid(pid, &status, 0) == -1) {
            if (errno != EINTR)
                break;
        }
    }

    if (WIFEXITED(status)) {
        result.exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        result.exit_code = 128 + WTERMSIG(status);
    }

    return result;
}

} // namespace clintrospect
