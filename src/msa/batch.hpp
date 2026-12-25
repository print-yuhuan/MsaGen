#pragma once
#include "import.hpp"
namespace msa {
struct BatchInput {
    std::filesystem::path path;
    std::string unit;
    ImportOptions options;
};
inline constexpr std::size_t batch_limit = 256;

std::vector<BatchInput> read_manifest(const std::filesystem::path &path);
Json analyze_batch(const std::vector<BatchInput> &items, const Json &config,
                   const std::atomic<bool> *cancel = nullptr,
                   const std::function<void(std::size_t)> &progress = {},
                   const Json &resume = nullptr);
void save_batch(const std::filesystem::path &path, const Json &report,
                const std::vector<BatchInput> &items);
} // namespace msa
