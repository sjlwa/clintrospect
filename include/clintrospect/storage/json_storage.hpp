#pragma once

#include "clintrospect/storage/storage.hpp"

namespace clintrospect {

// Atomic, versioned JSON storage for CLI models.
class JsonStorage final : public Storage {
public:
    Error save(const CLI& cli, const std::string& path) const override;
    Result<CLI> load(const std::string& path) const override;
    Error validate(const std::string& path) const override;
    Error update(const CLI& cli, const std::string& path) const override;
};

} // namespace clintrospect
