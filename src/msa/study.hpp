#pragma once
#include "core.hpp"

namespace msa {
Json read_json(const std::filesystem::path &path);
std::string study_id(const Result &study);
bool imported_study(const Result &study);
std::string study_label(const Result &study);
struct StudyRecord {
    Result result;
    Json receipt;
    std::string digest;
};
StudyRecord open_record(const std::filesystem::path &path);
void save_record(const std::filesystem::path &path, const Result &result, const Json &receipt,
                 ExistingFile policy);
} // namespace msa
