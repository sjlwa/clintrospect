#pragma once

#include "clintrospect/core/errors.hpp"
#include "clintrospect/model/cli.hpp"

#include <string>

namespace clintrospect {

// Persistent storage interface for explored CLI models.
class Storage {
public:
    virtual ~Storage() = default;

    virtual Error save(const CLI& cli, const std::string& path) const = 0;
    virtual Result<CLI> load(const std::string& path) const = 0;
    virtual Error validate(const std::string& path) const = 0;
    virtual Error update(const CLI& cli, const std::string& path) const = 0;
};

} // namespace clintrospect
