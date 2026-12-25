#pragma once
#include "msa/core.hpp"
#include <random>

namespace fs = std::filesystem;
namespace {
fs::path scratch;

// Each test process owns one new directory. Never fall back to public settings.
struct TestWorkspace {
    const fs::path folder = fs::temp_directory_path() / ("MsaGen-test-" + std::to_string(std::random_device{}()));
    TestWorkspace() {
        if (!fs::create_directory(folder))
            throw std::runtime_error("Cannot create test directory");
        scratch = folder;
    }
    ~TestWorkspace() {
        std::error_code ignored;
        fs::remove_all(folder, ignored);
    }
    TestWorkspace(const TestWorkspace &) = delete;
    TestWorkspace &operator=(const TestWorkspace &) = delete;
};
}

namespace msa {
fs::path config_path() {
    if (scratch.empty()) throw std::logic_error("Test directory not initialized");
    return scratch / "settings.json";
}
bool is_config_file(const fs::path &path) { return same_file_path(path, config_path()); }
} // namespace msa
