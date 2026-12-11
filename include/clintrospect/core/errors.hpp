#pragma once

#include <string>
#include <utility>

namespace clintrospect {

enum class ErrorCode {
    None,
    InvalidArgument,
    NotFound,
    IoError,
    ParseError,
    SchemaError,
    ExecutionError,
    Unsupported
};

struct Error {
    ErrorCode code = ErrorCode::None;
    std::string message;

    explicit operator bool() const noexcept {
        return code != ErrorCode::None;
    }
};

inline Error make_error(ErrorCode code, std::string message) {
    return Error{code, std::move(message)};
}

// Minimal result wrapper for operations that need to report an error without
// throwing. Callers must check ok() before reading value.
template <typename T>
struct Result {
    T value{};
    Error error{};

    bool ok() const noexcept {
        return !error;
    }
};

} // namespace clintrospect
