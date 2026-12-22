#pragma once

#include <filesystem>
#include <string>

#include <nlohmann/json.hpp>

struct SaveResult {
  bool ok = false;
  std::string path;
  std::string error;
};

SaveResult HandleDevSave(const std::filesystem::path& activeCharDir, const nlohmann::json& payload);
