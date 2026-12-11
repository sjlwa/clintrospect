#include "clintrospect/execution/process_runner.hpp"

#include <gtest/gtest.h>

#include <chrono>
#include <csignal>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <unistd.h>

#ifndef CLINTROSPECT_HELPER_DIR
#define CLINTROSPECT_HELPER_DIR ""
#endif

namespace {

using namespace clintrospect;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

std::string helper(const std::string& name) {
    return std::string(CLINTROSPECT_HELPER_DIR) + "/" + name;
}

std::string make_temp_path(const std::string& suffix) {
    static int counter = 0;

    return (
        fs::temp_directory_path() /
        ("clintrospect_test_" + std::to_string(::getpid()) + "_" +
         std::to_string(counter++) + suffix)
    ).string();
}

long long elapsed_ms(Clock::time_point start) {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               Clock::now() - start
    )
        .count();
}

TEST(ProcessRunnerTest, EmptyExecutableReportsSpawnError) {
    PosixProcessRunner runner;

    const auto result = runner.run("", {});

    EXPECT_TRUE(result.spawn_error);
    EXPECT_FALSE(result.error_message.empty());
    EXPECT_EQ(result.exit_code, -1);
}

TEST(ProcessRunnerTest, MissingExecutableReportsSpawnError) {
    PosixProcessRunner runner;

    const auto result = runner.run("clintrospect-nonexistent-binary-9f3a2b", {});

    EXPECT_TRUE(result.spawn_error);
    EXPECT_FALSE(result.error_message.empty());
    EXPECT_EQ(result.exit_code, -1);
}

TEST(ProcessRunnerTest, SuccessfulProcessReportsZeroExit) {
    PosixProcessRunner runner;

    const auto result = runner.run(helper("exit_with"), {"0"});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 0);
    EXPECT_FALSE(result.timed_out);
}

TEST(ProcessRunnerTest, NonZeroExitIsReported) {
    PosixProcessRunner runner;

    const auto result = runner.run(helper("exit_with"), {"7"});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 7);
}

TEST(ProcessRunnerTest, EmptyArgumentsAreAccepted) {
    PosixProcessRunner runner;

    const auto result = runner.run(helper("exit_with"), {});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 0);
}

TEST(ProcessRunnerTest, CapturesStdout) {
    PosixProcessRunner runner;

    const auto result = runner.run("/bin/echo", {"hello"});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 0);
    EXPECT_EQ(result.stdout_data, "hello\n");
    EXPECT_TRUE(result.stderr_data.empty());
}

TEST(ProcessRunnerTest, CapturesStderr) {
    PosixProcessRunner runner;

    const auto result = runner.run(helper("emit_both"), {});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 0);
    EXPECT_NE(result.stderr_data.find("err-line"), std::string::npos);
}

TEST(ProcessRunnerTest, CapturesStdoutAndStderrSimultaneously) {
    PosixProcessRunner runner;

    const auto result = runner.run(helper("emit_both"), {});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 0);
    EXPECT_NE(result.stdout_data.find("out-line"), std::string::npos);
    EXPECT_NE(result.stderr_data.find("err-line"), std::string::npos);
}

TEST(ProcessRunnerTest, TimesOutLongRunningProcess) {
    ProcessConfig config;
    config.timeout = std::chrono::milliseconds(100);
    config.termination_grace = std::chrono::milliseconds(100);

    PosixProcessRunner runner(config);

    const auto start = Clock::now();
    const auto result = runner.run("sleep", {"5"});

    EXPECT_TRUE(result.timed_out);
    EXPECT_LT(elapsed_ms(start), 2000);
}

TEST(ProcessRunnerTest, ReportsSignalTermination) {
    PosixProcessRunner runner;

    const auto result = runner.run(helper("signal_self"), {});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.exit_code, 128 + SIGTERM);
}

TEST(ProcessRunnerTest, PreservesOutputWithinLimits) {
    ProcessConfig config;
    config.max_stdout = 10000;
    config.max_stderr = 10000;
    config.max_total_output = 10000;

    PosixProcessRunner runner(config);

    const auto result = runner.run(helper("big_output"), {"out", "1000"});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.stdout_data.size(), 1000U);
    EXPECT_FALSE(result.output_limited);
}

TEST(ProcessRunnerTest, EnforcesPerStreamStdoutLimit) {
    ProcessConfig config;
    config.max_stdout = 100;
    config.max_stderr = 10000;
    config.max_total_output = 10000;

    PosixProcessRunner runner(config);

    const auto result = runner.run(helper("big_output"), {"out", "5000"});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_EQ(result.stdout_data.size(), 100U);
    EXPECT_TRUE(result.output_limited);
}

TEST(ProcessRunnerTest, EnforcesTotalOutputLimit) {
    ProcessConfig config;
    config.max_stdout = 10000;
    config.max_stderr = 10000;
    config.max_total_output = 150;

    PosixProcessRunner runner(config);

    const auto result = runner.run(helper("big_output"), {"both", "200"});

    EXPECT_FALSE(result.spawn_error);
    EXPECT_LE(
        result.stdout_data.size() + result.stderr_data.size(),
        config.max_total_output
    );
    EXPECT_TRUE(result.output_limited);
}

TEST(ProcessRunnerTest, TerminatesDescendantProcessesOnTimeout) {
    const std::string pid_path = make_temp_path("_child.pid");
    const std::string marker_path = make_temp_path("_survived");

    std::error_code ec;
    fs::remove(marker_path, ec);

    ProcessConfig config;
    config.timeout = std::chrono::milliseconds(300);
    config.termination_grace = std::chrono::milliseconds(100);

    PosixProcessRunner runner(config);

    const auto start = Clock::now();
    const auto result = runner.run(helper("spawn_child"), {pid_path, marker_path});

    EXPECT_TRUE(result.timed_out);
    EXPECT_LT(elapsed_ms(start), 2000);
    EXPECT_TRUE(fs::exists(pid_path));

    // The child would create the marker after 1s; the whole group must be gone.
    std::this_thread::sleep_for(std::chrono::milliseconds(1500));
    EXPECT_FALSE(fs::exists(marker_path));

    fs::remove(pid_path, ec);
    fs::remove(marker_path, ec);
}

} // namespace
