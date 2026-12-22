#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

struct ProjectProperty {
  std::string key;
  std::string text;
  std::string type;
  std::string condition;
  int order = 0;
  int index = 0;
  double minVal = 0.0;
  double maxVal = 100.0;
  double step = 1.0;
  nlohmann::json defaultValue;
  nlohmann::json currentValue;
};

std::wstring GetSettingsPath();
std::string MakeCharacterKey(const std::filesystem::path& charDir);

std::vector<ProjectProperty> LoadProjectProperties(
    const std::filesystem::path& charDir,
    const std::filesystem::path& templateDir,
    const std::wstring& settingsPathOverride = {});

bool EvaluateCondition(const std::string& condition, const std::vector<ProjectProperty>& props);

nlohmann::json LoadCharacterPropertyOverrides(const std::string& charKey,
                                              const std::wstring& pathOverride = {});
bool SaveCharacterPropertyOverrides(const std::string& charKey,
                                    const nlohmann::json& overrides,
                                    const std::wstring& pathOverride = {});
bool ResetCharacterPropertyOverrides(const std::string& charKey,
                                     const std::wstring& pathOverride = {});

nlohmann::json BuildWePropertiesPayload(const std::vector<ProjectProperty>& props);

unsigned long WeColorToColorRef(const std::string& weColor);
std::string ColorRefToWeColor(unsigned long colorRef);
