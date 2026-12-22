#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <filesystem>
#include <string>
#include <vector>

namespace ba {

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

std::wstring utf8ToWide(const std::string& utf8);
std::string wideToUtf8(const std::wstring& wide);
std::wstring toLowerWide(const std::wstring& s);

std::filesystem::path resolveDefaultTemplateDir(const std::filesystem::path& exeDir);
std::wstring getSettingsPath();
std::string makeCharacterKey(const std::filesystem::path& charDir);

std::vector<ProjectProperty> loadProjectProperties(
    const std::filesystem::path& charDir,
    const std::filesystem::path& templateDir,
    const std::wstring& settingsPathOverride = {});

bool evaluateCondition(const std::string& condition, const std::vector<ProjectProperty>& props);

nlohmann::json loadCharacterPropertyOverrides(const std::string& charKey,
                                              const std::wstring& pathOverride = {});
bool saveCharacterPropertyOverrides(const std::string& charKey,
                                    const nlohmann::json& overrides,
                                    const std::wstring& pathOverride = {});
bool resetCharacterPropertyOverrides(const std::string& charKey,
                                     const std::wstring& pathOverride = {});

nlohmann::json buildWePropertiesPayload(const std::vector<ProjectProperty>& props);

unsigned long weColorToColorRef(const std::string& weColor);
std::string colorRefToWeColor(unsigned long colorRef);
bool parseWeColorFloat3(const std::string& weColor, std::array<float, 3>& out);

} // namespace ba
