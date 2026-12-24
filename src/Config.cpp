#include "Config.h"

#include "PluginUtils.h"
#include "third_party/json.hpp"

#include <RE/T/TESDataHandler.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace
{
    using Json = nlohmann::json;

    DP::Config g_config;
    DP::Config g_baseConfig;

    bool                   g_hasResolvedProvider{ false };
    bool                   g_resolvedAutoProvider{ false };
    bool                   g_resolvedLastSeedLoaded{ false };
    bool                   g_resolvedSunHelmLoaded{ false };
    DP::FoodProvider       g_resolvedProvider{ DP::FoodProvider::kLastSeed };

    using IniMap = std::unordered_map<std::string, std::string>;

    std::string trimIni(std::string a_value)
    {
        const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
        while (!a_value.empty() && isSpace(static_cast<unsigned char>(a_value.front()))) {
            a_value.erase(a_value.begin());
        }
        while (!a_value.empty() && isSpace(static_cast<unsigned char>(a_value.back()))) {
            a_value.pop_back();
        }
        return a_value;
    }

    std::string stripQuotes(std::string a_value)
    {
        if (a_value.size() >= 2) {
            const auto first = a_value.front();
            const auto last = a_value.back();
            if ((first == '"' && last == '"') || (first == '\'' && last == '\'')) {
                a_value = a_value.substr(1, a_value.size() - 2);
            }
        }
        return a_value;
    }

    IniMap readIniFile(const std::filesystem::path& a_path)
    {
        IniMap result;
        std::ifstream file(a_path);
        if (!file) {
            return result;
        }

        std::string line;
        std::string section;
        bool firstLine = true;
        while (std::getline(file, line)) {
            if (firstLine && line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
            firstLine = false;
            line = trimIni(std::move(line));
            if (line.empty() || line.front() == ';' || line.front() == '#') {
                continue;
            }
            if (line.front() == '[' && line.back() == ']') {
                section = trimIni(line.substr(1, line.size() - 2));
                continue;
            }
            const auto equals = line.find('=');
            if (equals == std::string::npos) {
                continue;
            }
            auto key = trimIni(line.substr(0, equals));
            auto value = stripQuotes(trimIni(line.substr(equals + 1)));
            if (!section.empty() && !key.empty()) {
                result[section + "/" + key] = std::move(value);
            }
        }
        return result;
    }

    void mergeIni(IniMap& a_target, const IniMap& a_source)
    {
        for (const auto& [key, value] : a_source) {
            a_target[key] = value;
        }
    }

    const std::string* iniValue(const IniMap& a_values, const char* a_section, const char* a_key)
    {
        const auto key = std::string{ a_section } + "/" + a_key;
        const auto it = a_values.find(key);
        return it != a_values.end() ? std::addressof(it->second) : nullptr;
    }

    const char* providerName(DP::FoodProvider a_provider)
    {
        return a_provider == DP::FoodProvider::kLastSeed ? "lastseed" : "sunhelm";
    }

    void applyFoodProfile(DP::FoodSettings& a_food, DP::FoodProvider a_provider)
    {
        const auto& profile = a_provider == DP::FoodProvider::kLastSeed
                                  ? a_food.lastSeedProfile
                                  : a_food.sunHelmProfile;
        a_food.provider = a_provider;
        a_food.fatLossMinHunger = profile.fatLossMinHunger;
        a_food.tiers = profile.tiers;
    }

    struct ProviderDetection
    {
        DP::FoodProvider provider{ DP::FoodProvider::kLastSeed };
        bool             lastSeedLoaded{ false };
        bool             sunHelmLoaded{ false };
        bool             dataHandlerReady{ false };
    };

    ProviderDetection detectFoodProvider()
    {
        ProviderDetection detection;
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return detection;
        }
        detection.dataHandlerReady = true;
        detection.lastSeedLoaded = DP::IsPluginLoaded("LastSeed.esp");
        detection.sunHelmLoaded = DP::IsPluginLoaded("SunHelmSurvival.esp");
        detection.provider = detection.lastSeedLoaded
                                 ? DP::FoodProvider::kLastSeed
                                 : (detection.sunHelmLoaded ? DP::FoodProvider::kSunHelm
                                                            : DP::FoodProvider::kLastSeed);
        return detection;
    }

    bool applyMCMOverrides(DP::Config& a_config)
    {
        IniMap values;
        const auto userPath = std::filesystem::path{ "Data/MCM/Settings/DynamicPhysique.ini" };

        const auto user = readIniFile(userPath);
        if (user.empty()) {
            // The JSON file is the default source. MCM only takes precedence
            // when the user has already saved values in MCM/Settings.
            return false;
        }

        mergeIni(values, user);

        int applied = 0;

        const auto applyFloat = [&](const char* a_section, const char* a_key, float& a_target, float a_min, float a_max) {
            if (const auto* value = iniValue(values, a_section, a_key)) {
                try {
                    a_target = (std::clamp)(std::stof(*value), a_min, a_max);
                    ++applied;
                } catch (const std::exception&) {
                    SKSE::log::warn("Config: invalid MCM value {}.{}='{}'", a_section, a_key, *value);
                }
            }
        };

        const auto applyInt = [&](const char* a_section, const char* a_key, int& a_target, int a_min, int a_max) {
            if (const auto* value = iniValue(values, a_section, a_key)) {
                try {
                    a_target = (std::clamp)(static_cast<int>(std::lround(std::stof(*value))), a_min, a_max);
                    ++applied;
                } catch (const std::exception&) {
                    SKSE::log::warn("Config: invalid MCM value {}.{}='{}'", a_section, a_key, *value);
                }
            }
        };

        const auto applyBool = [&](const char* a_section, const char* a_key, bool& a_target) {
            if (const auto* value = iniValue(values, a_section, a_key)) {
                auto text = *value;
                std::transform(text.begin(), text.end(), text.begin(),
                    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (text == "1" || text == "true" || text == "yes" || text == "on") {
                    a_target = true;
                    ++applied;
                } else if (text == "0" || text == "false" || text == "no" || text == "off") {
                    a_target = false;
                    ++applied;
                } else {
                    SKSE::log::warn("Config: invalid MCM bool {}.{}='{}'", a_section, a_key, *value);
                }
            }
        };

        const auto applyTier = [&](const char* a_key, const char* a_tier) {
            if (const auto* value = iniValue(values, "Food", a_key)) {
                try {
                    const auto points = (std::clamp)(std::stof(*value), 1.0f, 5000.0f);
                    for (auto& tier : a_config.food.tiers) {
                        if (tier.name == a_tier) {
                            tier.points = points;
                            ++applied;
                            break;
                        }
                    }
                } catch (const std::exception&) {
                    SKSE::log::warn("Config: invalid MCM value Food.{}='{}'", a_key, *value);
                }
            }
        };

        const auto applySkill = [&](const char* a_key, const char* a_skill) {
            if (const auto* value = iniValue(values, "Exercise", a_key)) {
                try {
                    const auto weight = (std::clamp)(std::stof(*value), 0.0f, 10.0f);
                    const auto it = a_config.exercise.skills.find(a_skill);
                    if (it != a_config.exercise.skills.end()) {
                        it->second = weight;
                    } else {
                        a_config.exercise.skills.emplace(a_skill, weight);
                    }
                    ++applied;
                } catch (const std::exception&) {
                    SKSE::log::warn("Config: invalid MCM value Exercise.{}='{}'", a_key, *value);
                }
            }
        };

        applyFloat("State", "fFatGainPerPoint", a_config.state.fatGainPerPoint, 0.0f, 1.0f);
        applyFloat("State", "fMuscleGainPerTrainingPoint", a_config.state.muscleGainPerTrainingPoint, 0.0f, 1.0f);
        applyFloat("State", "fMuscleGainPerFoodPoint", a_config.state.muscleGainPerFoodPoint, 0.0f, 1.0f);
        applyFloat("State", "fFatBurnPerTrainingPoint", a_config.state.fatBurnPerTrainingPoint, 0.0f, 1.0f);
        applyFloat("State", "fFatDecayPerDay", a_config.state.fatDecayPerDay, 0.0f, 1.0f);
        applyFloat("State", "fMuscleDecayPerDay", a_config.state.muscleDecayPerDay, 0.0f, 1.0f);
        applyFloat("State", "fMuscleDecayDelayDays", a_config.state.muscleDecayDelayDays, 0.0f, 365.0f);
        applyFloat("State", "fDailyTrainingCap", a_config.state.dailyTrainingCap, 0.0f, 10000.0f);
        applyFloat("State", "fFatGainCurve", a_config.state.fatGainCurve, 0.1f, 10.0f);
        applyFloat("State", "fMuscleGainCurve", a_config.state.muscleGainCurve, 0.1f, 10.0f);
        applyFloat("State", "fFatAbsorptionHours", a_config.state.fatAbsorptionHours, 0.0f, 168.0f);

        applyFloat("Food", "fDefaultPoints", a_config.food.defaultPoints, 0.0f, 5000.0f);
        const auto* thresholdKey = a_config.food.provider == DP::FoodProvider::kLastSeed
                                       ? "fFatLossMinHungerLastSeed"
                                       : "fFatLossMinHungerSunHelm";
        if (iniValue(values, "Food", thresholdKey)) {
            applyFloat("Food", thresholdKey, a_config.food.fatLossMinHunger, 0.0f, 5000.0f);
        } else {
            // Keep existing user settings from 1.1.0 and earlier working.
            applyFloat("Food", "fFatLossMinHunger", a_config.food.fatLossMinHunger, 0.0f, 5000.0f);
        }
        applyTier("fLightPoints", "light");
        applyTier("fMediumPoints", "medium");
        applyTier("fHeavyPoints", "heavy");
        applyTier("fSoupPoints", "soup");

        applyBool("Exercise", "bSkillXpTraining", a_config.exercise.useSkillXpTraining);
        applyBool("Exercise", "bSkillTreeHoldTraining", a_config.exercise.useSkillTreeHoldTraining);

        applySkill("fOneHanded", "OneHanded");
        applySkill("fTwoHanded", "TwoHanded");
        applySkill("fBlock", "Block");
        applySkill("fHeavyArmor", "HeavyArmor");
        applySkill("fLightArmor", "LightArmor");
        applySkill("fSmithing", "Smithing");
        applySkill("fArchery", "Archery");

        applyFloat("Body", "fMaxMorph", a_config.body.maxMorph, 0.0f, 5.0f);
        applyFloat("Body", "fMorphCap", a_config.body.morphCap, 0.0f, 5.0f);

        applyFloat("Face", "fMaxDelta", a_config.face.maxDelta, 0.0f, 1.0f);
        applyFloat("Face", "fThreshold", a_config.timing.faceThreshold, 0.0f, 1.0f);
        applyFloat("Face", "fMinHours", a_config.timing.faceMinHours, 0.0f, 720.0f);

        applyInt("Timing", "iBodyDebounceMs", a_config.timing.bodyDebounceMs, 0, 60000);
        applyFloat("Timing", "fTickSeconds", a_config.timing.tickSeconds, 0.05f, 60.0f);

        applyBool("Compat", "bRestoreWeightAfterSleep", a_config.compat.restoreWeightAfterSleep);
        applyBool("Compat", "bObeyRaceMenuOpen", a_config.compat.obeyRaceMenuOpen);
        applyBool("Compat", "bLogMissingMorphs", a_config.compat.logMissingMorphs);

        applyBool("NPC", "bEnableNpcRolls", a_config.npc.enabled);

        applyBool("HUD", "bShowHud", a_config.hud.showHud);
        applyBool("HUD", "bShowFat", a_config.hud.showFat);
        applyBool("HUD", "bShowMuscle", a_config.hud.showMuscle);
        applyInt("HUD", "iLabelMode", a_config.hud.labelMode, 0, 1);
        applyInt("HUD", "iHudX", a_config.hud.x, 0, 1279);
        applyInt("HUD", "iHudY", a_config.hud.y, 0, 719);
        applyInt("HUD", "iHudScalePercent", a_config.hud.scalePercent, 25, 200);

        if (applied > 0) {
            SKSE::log::info("Config: {} values applied from MCM", applied);
        }
        return applied > 0;
    }

    void warnType(const char* a_section, const char* a_key)
    {
        SKSE::log::warn("Config: invalid type at {}.{}; using default value", a_section, a_key);
    }

    template <class T>
    void readNumber(const Json& a_json, const char* a_section, const char* a_key, T& a_out)
    {
        if (!a_json.contains(a_key)) {
            return;
        }
        const auto& value = a_json.at(a_key);
        if (!value.is_number()) {
            warnType(a_section, a_key);
            return;
        }
        a_out = value.get<T>();
    }

    void readBool(const Json& a_json, const char* a_section, const char* a_key, bool& a_out)
    {
        if (!a_json.contains(a_key)) {
            return;
        }
        const auto& value = a_json.at(a_key);
        if (!value.is_boolean()) {
            warnType(a_section, a_key);
            return;
        }
        a_out = value.get<bool>();
    }

    void readString(const Json& a_json, const char* a_section, const char* a_key, std::string& a_out)
    {
        if (!a_json.contains(a_key)) {
            return;
        }
        const auto& value = a_json.at(a_key);
        if (!value.is_string()) {
            warnType(a_section, a_key);
            return;
        }
        a_out = value.get<std::string>();
    }

    template <class T>
    void clampValue(T& a_value, T a_min, T a_max)
    {
        a_value = (std::clamp)(a_value, a_min, a_max);
    }

    void parseSliders(
        const Json&                  a_array,
        std::vector<DP::SliderWeight>& a_out,
        const char*                  a_section,
        const char*                  a_key)
    {
        if (!a_array.is_array()) {
            warnType(a_section, a_key);
            return;
        }

        std::vector<DP::SliderWeight> parsed;
        parsed.reserve(a_array.size());

        for (const auto& item : a_array) {
            if (!item.is_object()) {
                continue;
            }
            DP::SliderWeight slider;
            readString(item, a_section, "name", slider.name);
            readNumber(item, a_section, "weight", slider.weight);
            if (slider.name.empty()) {
                continue;
            }
            clampValue(slider.weight, -5.0f, 5.0f);
            parsed.push_back(std::move(slider));
        }

        if (!parsed.empty()) {
            a_out = std::move(parsed);
        }
    }

    void parseFaceWeights(
        const Json&                a_array,
        std::vector<DP::FaceWeight>& a_out,
        const char*                a_section,
        const char*                a_key)
    {
        if (!a_array.is_array()) {
            warnType(a_section, a_key);
            return;
        }

        std::vector<DP::FaceWeight> parsed;
        parsed.reserve(a_array.size());

        for (const auto& item : a_array) {
            if (!item.is_object()) {
                continue;
            }
            DP::FaceWeight weight;
            readString(item, a_section, "morph", weight.morph);
            readNumber(item, a_section, "weight", weight.weight);
            if (weight.morph.empty()) {
                continue;
            }
            clampValue(weight.weight, -1.0f, 1.0f);
            parsed.push_back(std::move(weight));
        }

        a_out = std::move(parsed);
    }

    void parseTiers(
        const Json&               a_array,
        std::vector<DP::FoodTier>& a_out)
    {
        if (!a_array.is_array()) {
            warnType("food", "tiers");
            return;
        }

        std::vector<DP::FoodTier> parsed;
        parsed.reserve(a_array.size());

        for (const auto& item : a_array) {
            if (!item.is_object()) {
                continue;
            }

            DP::FoodTier tier;
            readString(item, "food", "name", tier.name);
            readNumber(item, "food", "points", tier.points);
            readString(item, "food", "amountGlobal", tier.amountGlobal);
            if (tier.name.empty() || tier.points <= 0.0f) {
                continue;
            }

            if (item.contains("keywords") && item.at("keywords").is_array()) {
                for (const auto& keyword : item.at("keywords")) {
                    if (keyword.is_string()) {
                        tier.keywords.push_back(keyword.get<std::string>());
                    }
                }
            } else if (item.contains("keyword") && item.at("keyword").is_string()) {
                tier.keywords.push_back(item.at("keyword").get<std::string>());
            }

            if (item.contains("formLists") && item.at("formLists").is_array()) {
                for (const auto& formList : item.at("formLists")) {
                    if (formList.is_string()) {
                        tier.formLists.push_back(formList.get<std::string>());
                    }
                }
            } else if (item.contains("formList") && item.at("formList").is_string()) {
                tier.formLists.push_back(item.at("formList").get<std::string>());
            }

            clampValue(tier.points, 1.0f, 5000.0f);
            parsed.push_back(std::move(tier));
        }

        if (!parsed.empty()) {
            a_out = std::move(parsed);
        }
    }

    void parseSkills(const Json& a_json, std::unordered_map<std::string, float>& a_out)
    {
        if (!a_json.is_object()) {
            warnType("exercise", "skills");
            return;
        }

        std::unordered_map<std::string, float> parsed;
        for (const auto& [key, value] : a_json.items()) {
            if (!value.is_number()) {
                continue;
            }
            auto weight = value.get<float>();
            clampValue(weight, 0.0f, 10.0f);
            parsed.emplace(key, weight);
        }

        if (!parsed.empty()) {
            a_out = std::move(parsed);
        }
    }

    void parseBodySide(const Json& a_json, DP::BodySide& a_out, const char* a_side)
    {
        if (!a_json.is_object()) {
            return;
        }

        if (a_json.contains("fat")) {
            parseSliders(a_json.at("fat"), a_out.fat, a_side, "fat");
        }
        if (a_json.contains("muscle")) {
            parseSliders(a_json.at("muscle"), a_out.muscle, a_side, "muscle");
        }
    }
}

namespace DP
{
    void Config::ApplyDefaults(Config& a_config)
    {
        a_config.schemaVersion = 1;

        a_config.state = StateSettings{};

        a_config.food.provider = FoodProvider::kLastSeed;
        a_config.food.autoProvider = true;
        a_config.food.defaultPoints = 10.0f;
        a_config.food.lastSeedProfile.fatLossMinHunger = 40.0f;
        a_config.food.lastSeedProfile.tiers = {
            { "minor", 10.0f, "_Seed_RestoreHungerMinorAmount", {}, { "_Seed_Food_RestoreHungerMinor" } },
            { "major", 30.0f, "_Seed_RestoreHungerMajorAmount", {}, { "_Seed_Food_RestoreHungerMajor" } },
            { "superior", 50.0f, "_Seed_RestoreHungerSuperiorAmount", {}, { "_Seed_Food_RestoreHungerSuperior" } },
            { "massive", 70.0f, "_Seed_RestoreHungerMassiveAmount", {}, { "_Seed_Food_RestoreHungerMassive" } }
        };
        a_config.food.sunHelmProfile.fatLossMinHunger = 140.0f;
        a_config.food.sunHelmProfile.tiers = {
            { "light", 40.0f, "", { "_SH_LightFoodKeyword" }, { "_SHFoodLightList" } },
            { "medium", 75.0f, "", { "_SH_MediumFoodKeyword" }, { "_SHFoodMediumList" } },
            { "heavy", 125.0f, "", { "_SH_HeavyFoodKeyword" }, { "_SHFoodHeavyList" } },
            { "soup", 75.0f, "", { "_SH_SoupKeyword" }, { "_SHSoupList" } }
        };
        a_config.food.fatLossMinHunger = a_config.food.lastSeedProfile.fatLossMinHunger;
        a_config.food.tiers = a_config.food.lastSeedProfile.tiers;
        a_config.food.ignoreKeywords = {
            "_SH_DrinkKeyword",
            "_SH_AlcoholDrinkKeyword",
            "_SHSaltWaterKeyword",
            "_SHFoodIgnoreKeyword"
        };
        a_config.food.ignoreFormLists = {
            "_SHFoodIgnoreList",
            "_SHDrinkList",
            "_SHAlcoholList"
        };
        a_config.food.itemOverrides.clear();

        a_config.exercise.useSkillXpTraining = true;
        a_config.exercise.useSkillTreeHoldTraining = true;
        a_config.exercise.skills = {
            { "OneHanded", 1.0f },
            { "TwoHanded", 1.2f },
            { "Block", 0.8f },
            { "HeavyArmor", 1.0f },
            { "LightArmor", 0.7f },
            { "Smithing", 0.6f },
            { "Archery", 0.8f }
        };

        a_config.body.maxMorph = 1.0f;
        a_config.body.morphCap = 1.25f;
        a_config.body.easing = "easeOut";
        a_config.body.easingPower = 2.5f;

        // Weights proportional to the "Chubby Belly" preset (max big/small
        // values, normalized per category). Includes the preset's realistic
        // breast fat; no cosmetic nipple/areola or stylized curve sliders.
        a_config.body.female.fat = {
            { "CalfFBThicc_v2", 0.75f },
            { "ChubbyLegs", 0.75f },
            { "Waist", 0.75f },
            { "ChubbyArms", 0.65f },
            { "Arms", 0.53f },
            { "ChubbyButt", 0.49f },
            { "CalfSize", 0.46f },
            { "ButtSaggy_v2", 0.42f },
            { "Thighs", 0.39f },
            { "WideWaistLine", 0.34f },
            { "ThighOutsideThicc_v2", 0.32f },
            { "Hips", 0.29f },
            { "CalfSmooth", 0.27f },
            { "BigBelly", 0.22f },
            { "Butt", 0.14f },
            { "BackWing_v2", 0.13f },
            { "BellyFrontUpFat_v2", 0.13f },
            { "Belly", 0.11f },
            { "BellyFrontDownFat_v2", 0.11f },
            { "ChubbyWaist", 0.11f },
            { "Back", 0.09f },
            { "BigTorso", 0.08f },
            { "BellySideDownFat_v2", 0.07f },
            { "BellySideUpFat_v2", 0.06f },
            { "BellyUnder_v2", 0.04f },
            { "Breasts", 0.75f },
            { "BreastCenterBig", 0.75f },
            { "BreastGravity2", 0.36f },
            { "BreastWidth", 0.29f },
            { "BreastCenter", 0.29f },
            { "ChestWidth", 0.27f },
            { "MuscleAbs", -0.35f },
            { "MuscleMoreAbs_v2", -0.20f }
        };
        // Weights proportional to the "TRBC2 - Muscle Mother" preset with a
        // realistic athletic scale (peak ~0.715 = 0.55 x 1.30, a further 30%
        // more muscle). No fat-chest sliders.
        a_config.body.female.muscle = {
            { "MuscleButt", 0.72f },
            { "MuscleAbs", 0.43f },
            { "MuscleLegs", 0.43f },
            { "MuscleMoreLegs_v2", 0.43f },
            { "MusclePecs", 0.43f },
            { "MuscleArms", 0.36f },
            { "MuscleMoreAbs_v2", 0.31f },
            { "MuscleMoreArms_v2", 0.31f },
            { "CalfFBThicc_v2", 0.29f },
            { "CalfSize", 0.29f },
            { "MuscleBack_v2", 0.29f },
            { "Thighs", 0.29f },
            { "ForearmSize", 0.22f },
            { "ThighOutsideThicc_v2", 0.22f },
            { "Arms", 0.14f },
            { "ThighFBThicc_v2", 0.08f }
        };
        // Weights proportional to the "HIMBO PAU Bola V5" preset. TorsoFlatAbs
        // and PecsFlatten are kept moderate for the covered, undefined look.
        a_config.body.male.fat = {
            { "BellySmooth", 0.65f },
            { "ButtSaggy", 0.65f },
            { "ButtSide", 0.65f },
            { "Chubby", 0.65f },
            { "PecsSaggy", 0.65f },
            { "TorsoLower", 0.65f },
            { "TorsoMass", 0.65f },
            { "LegsFemurBack", 0.45f },
            { "TorsoFlatAbs", 0.80f },
            { "PecsPosH", 0.39f },
            { "PecsCrease", 0.33f },
            { "TorsoHipLarge", 0.33f },
            { "TorsoMassSmooth", 0.33f },
            { "PecsFlatten", 0.40f },
            { "TorsoBackCenter", 0.26f },
            { "TorsoBackSlope", 0.26f },
            { "TorsoWidth", 0.26f },
            { "ButtCenterPush", 0.20f },
            { "TorsoBackShape", 0.13f }
        };
        // Weights proportional to the "HIMBO PAU Medium V Shape" preset.
        a_config.body.male.muscle = {
            { "ArmsBrachio", 0.65f },
            { "ArmsDelts", 0.65f },
            { "ArmsTrapsValleys", 0.65f },
            { "TorsoSterDepth", 0.65f },
            { "TorsoSterWidth", 0.65f },
            { "TorsoVLine", 0.65f },
            { "TorsoBackSerratusMid", 0.59f },
            { "ArmsBiceps", 0.45f },
            { "ButtCurve", 0.45f },
            { "PecsSize", 0.45f },
            { "TorsoBackObliques", 0.39f },
            { "TorsoBackShape", 0.39f },
            { "ArmsTrapsMeat", 0.33f },
            { "LegsGlutes", 0.33f },
            { "PecsWidth", 0.33f },
            { "ArmsDeltsLower", 0.26f },
            { "ArmsSide", 0.26f },
            { "LegsThigh", 0.26f },
            { "ArmsBicepsBack", 0.20f },
            { "ArmsDeltsShape", 0.20f },
            { "ArmsDeltsUpper", 0.20f },
            { "ArmsFore", 0.20f },
            { "ArmsShoulders", 0.20f },
            { "ArmsTrapsPush", 0.20f },
            { "LegsSize", 0.20f },
            { "PecsClavicle", 0.20f },
            { "PecsCrease", 0.20f },
            { "TorsoBackSize", 0.20f },
            { "TorsoMass", 0.20f },
            { "ButtBooty", 0.13f },
            { "LegsCalfLower", 0.13f },
            { "LegsCalfUpper", 0.13f },
            { "LegsCalfWidth", 0.13f },
            { "PecsMass", 0.13f },
            { "PecsMinor", 0.13f },
            { "PecsPush", 0.13f },
            { "PecsSide", 0.13f },
            { "TorsoShoulderInc", 0.13f },
            { "LegsFemurLower", 0.10f },
            { "ArmsDeltsBack", 0.07f },
            { "TorsoBackDefinition", 0.07f }
        };
        a_config.face.maxDelta = 0.5f;

        a_config.face.fat = {
            { "NoseLongShort", 0.10f },
            { "NoseUpDown", 0.10f },
            { "JawUpDown", 0.15f },
            { "JawNarrowWide", 0.35f },
            { "JawForwardBack", 0.20f },
            { "CheeksUpDown", 0.75f },
            { "CheeksForwardBack", 0.55f },
            { "EyesUpDown", 0.12f },
            { "EyesInOut", 0.14f },
            { "BrowsUpDown", 0.12f },
            { "BrowsInOut", 0.08f },
            { "BrowsForwardBack", 0.10f },
            { "LipsUpDown", 0.12f },
            { "LipsInOut", 0.26f },
            { "ChinNarrowWide", 0.30f },
            { "ChinUpDown", 0.15f },
            { "ChinUnderbiteOverbite", 0.12f },
            { "EyesForwardBack", 0.08f }
        };

        a_config.face.extended = {
            { "RANs_Weight", 0.78f },
            { "CME_CheeksBlow", 0.90f },
            { "CME_CheeksWidth", 0.65f },
            { "CME_CheeksBoneInOut", 0.55f },
            { "CME_JawWidth", 0.35f },
            { "CME_JawBackForward", 0.20f },
            { "CME_ChinWidth", 0.30f },
            { "CME_ChinBackForward", 0.15f },
            { "CME_UnderChinSlope", 0.45f },
            { "CME_MouthWidth", 0.15f },
            { "CME_UpperLipHeight", 0.24f },
            { "CME_LowerLipHeight", 0.24f },
            { "NSK_CheekShape", 0.70f },
            { "NSK_JawShape", 0.30f },
            { "NSK_LipThickness", 0.35f },
            { "NSK_MouthWidth", 0.15f },
            { "EFM_Cheek_Width", 0.70f },
            { "EFM_Cheek_Depth", 0.70f },
            { "EFM_Cheek_Shape", 0.70f },
            { "EFM_Cheek_Height", 0.35f },
            { "EFM_Jaw_Width", 0.30f },
            { "EFM_Jaw_Shape", 0.25f },
            { "EFM_Jaw_Depth", 0.15f },
            { "EFM_Jaw_Height", 0.10f },
            { "EFM_Chin_Width", 0.30f },
            { "EFM_Chin_Shape", 0.25f },
            { "EFM_Chin_Depth", 0.15f },
            { "EFM_Chin_Height", 0.10f },
            { "EFM_Lip_Upper_Thickness", 0.34f },
            { "EFM_Lip_Lower_Thickness", 0.34f },
            { "EFM_Lip_Width", 0.15f },
            { "EFM_Face_Depth", 0.30f },
            { "EFM_Face_Height", 0.12f },
            { "EFM_Nose_Width", 0.10f },
            { "EFM_Nose_Tip_Width", 0.10f },
            { "EFM_Nose_Wing_Width", 0.10f },
            { "EFM_Brow_Thickness", 0.10f },
            { "EFM_Brow_Height", 0.08f }
        };

        a_config.timing = TimingSettings{};

        a_config.compat = CompatSettings{};
        a_config.hud = HudSettings{};
        a_config.npc = NpcSettings{};
    }

    std::filesystem::path Config::Path()
    {
        return std::filesystem::path{ "Data/SKSE/Plugins/DynamicPhysique/config.json" };
    }

    bool Config::Load()
    {
        g_hasResolvedProvider = false;

        Config loaded;
        ApplyDefaults(loaded);

        const auto path = Path();
        std::ifstream file(path);
        if (!file) {
            SKSE::log::warn("Config: {} not found; using default values",
                path.string());
            g_baseConfig = loaded;
            applyMCMOverrides(loaded);
            g_config = std::move(loaded);
            return false;
        }

        Json root;
        try {
            file >> root;
        } catch (const std::exception& e) {
            SKSE::log::error("Config: error parsing {}: {}", path.string(), e.what());
            g_baseConfig = loaded;
            applyMCMOverrides(loaded);
            g_config = std::move(loaded);
            return false;
        }

        if (!root.is_object()) {
            SKSE::log::error("Config: root of {} is not a JSON object", path.string());
            g_baseConfig = loaded;
            applyMCMOverrides(loaded);
            g_config = std::move(loaded);
            return false;
        }

        readNumber(root, "root", "schemaVersion", loaded.schemaVersion);
        clampValue(loaded.schemaVersion, 1, 100);

        if (root.contains("state") && root.at("state").is_object()) {
            const auto& state = root.at("state");
            readNumber(state, "state", "fatGainPerPoint", loaded.state.fatGainPerPoint);
            readNumber(state, "state", "muscleGainPerTrainingPoint", loaded.state.muscleGainPerTrainingPoint);
            readNumber(state, "state", "muscleGainPerFoodPoint", loaded.state.muscleGainPerFoodPoint);
            readNumber(state, "state", "fatBurnPerTrainingPoint", loaded.state.fatBurnPerTrainingPoint);
            readNumber(state, "state", "fatDecayPerDay", loaded.state.fatDecayPerDay);
            readNumber(state, "state", "muscleDecayPerDay", loaded.state.muscleDecayPerDay);
            readNumber(state, "state", "muscleDecayDelayDays", loaded.state.muscleDecayDelayDays);
            readNumber(state, "state", "dailyTrainingCap", loaded.state.dailyTrainingCap);
            readNumber(state, "state", "fatGainCurve", loaded.state.fatGainCurve);
            readNumber(state, "state", "muscleGainCurve", loaded.state.muscleGainCurve);
            readNumber(state, "state", "fatAbsorptionHours", loaded.state.fatAbsorptionHours);
        }

        clampValue(loaded.state.fatGainPerPoint, 0.0f, 1.0f);
        clampValue(loaded.state.muscleGainPerTrainingPoint, 0.0f, 1.0f);
        clampValue(loaded.state.muscleGainPerFoodPoint, 0.0f, 1.0f);
        clampValue(loaded.state.fatBurnPerTrainingPoint, 0.0f, 1.0f);
        clampValue(loaded.state.fatDecayPerDay, 0.0f, 1.0f);
        clampValue(loaded.state.muscleDecayPerDay, 0.0f, 1.0f);
        clampValue(loaded.state.muscleDecayDelayDays, 0.0f, 365.0f);
        clampValue(loaded.state.dailyTrainingCap, 0.0f, 10000.0f);
        clampValue(loaded.state.fatGainCurve, 0.1f, 10.0f);
        clampValue(loaded.state.muscleGainCurve, 0.1f, 10.0f);
        clampValue(loaded.state.fatAbsorptionHours, 0.0f, 168.0f);

        if (root.contains("food") && root.at("food").is_object()) {
            const auto& food = root.at("food");
            if (food.contains("provider") && food.at("provider").is_string()) {
                const auto provider = food.at("provider").get<std::string>();
                if (provider == "auto" || provider == "Auto") {
                    loaded.food.autoProvider = true;
                } else if (provider == "lastseed" || provider == "last_seed" || provider == "LastSeed") {
                    loaded.food.autoProvider = false;
                    loaded.food.provider = FoodProvider::kLastSeed;
                } else if (provider == "sunhelm" || provider == "SunHelm") {
                    loaded.food.autoProvider = false;
                    loaded.food.provider = FoodProvider::kSunHelm;
                } else {
                    SKSE::log::warn("Config: unknown food.provider '{}'; using automatic detection", provider);
                }
            }
            readNumber(food, "food", "defaultPoints", loaded.food.defaultPoints);
            clampValue(loaded.food.defaultPoints, 0.0f, 5000.0f);

            const bool hasLegacyThreshold = food.contains("fatLossMinHunger");
            float legacyThreshold = loaded.food.fatLossMinHunger;
            if (hasLegacyThreshold) {
                readNumber(food, "food", "fatLossMinHunger", legacyThreshold);
                clampValue(legacyThreshold, 0.0f, 5000.0f);
            }

            const bool hasLegacyTiers = food.contains("tiers");
            std::vector<FoodTier> legacyTiers = loaded.food.tiers;
            if (hasLegacyTiers) {
                parseTiers(food.at("tiers"), legacyTiers);
            }

            bool hasProfiles = false;
            if (food.contains("profiles") && food.at("profiles").is_object()) {
                hasProfiles = true;
                const auto& profiles = food.at("profiles");

                const auto parseProfile = [&](const char* a_key, FoodProfile& a_profile) {
                    if (!profiles.contains(a_key) || !profiles.at(a_key).is_object()) {
                        return;
                    }
                    const auto& profile = profiles.at(a_key);
                    readNumber(profile, "food.profiles", "fatLossMinHunger", a_profile.fatLossMinHunger);
                    clampValue(a_profile.fatLossMinHunger, 0.0f, 5000.0f);
                    if (profile.contains("tiers")) {
                        parseTiers(profile.at("tiers"), a_profile.tiers);
                    }
                };

                parseProfile("lastseed", loaded.food.lastSeedProfile);
                parseProfile("sunhelm", loaded.food.sunHelmProfile);
            }

            if (hasProfiles) {
                if (loaded.food.autoProvider) {
                    applyFoodProfile(loaded.food, FoodProvider::kLastSeed);
                } else {
                    applyFoodProfile(loaded.food, loaded.food.provider);
                }
            } else {
                if (hasLegacyThreshold) {
                    loaded.food.fatLossMinHunger = legacyThreshold;
                }
                if (hasLegacyTiers) {
                    loaded.food.tiers = std::move(legacyTiers);
                }
                if (loaded.food.autoProvider) {
                    // An automatic config without profiles uses its top-level
                    // tiers for whichever provider is detected at data load.
                    loaded.food.lastSeedProfile.fatLossMinHunger = loaded.food.fatLossMinHunger;
                    loaded.food.lastSeedProfile.tiers = loaded.food.tiers;
                    loaded.food.sunHelmProfile.fatLossMinHunger = loaded.food.fatLossMinHunger;
                    loaded.food.sunHelmProfile.tiers = loaded.food.tiers;
                }
            }

            auto parseStringArray = [](const Json& a_array, std::vector<std::string>& a_out) {
                if (!a_array.is_array()) {
                    return;
                }
                std::vector<std::string> parsed;
                for (const auto& value : a_array) {
                    if (value.is_string()) {
                        parsed.push_back(value.get<std::string>());
                    }
                }
                if (!parsed.empty()) {
                    a_out = std::move(parsed);
                }
            };

            if (food.contains("ignoreKeywords")) {
                parseStringArray(food.at("ignoreKeywords"), loaded.food.ignoreKeywords);
            }
            if (food.contains("ignoreFormLists")) {
                parseStringArray(food.at("ignoreFormLists"), loaded.food.ignoreFormLists);
            }

            if (food.contains("itemOverrides") && food.at("itemOverrides").is_object()) {
                for (const auto& [key, value] : food.at("itemOverrides").items()) {
                    if (value.is_number()) {
                        auto points = value.get<float>();
                        clampValue(points, 0.0f, 5000.0f);
                        loaded.food.itemOverrides.emplace(key, points);
                    }
                }
            }
        }

        if (root.contains("exercise") && root.at("exercise").is_object()) {
            const auto& exercise = root.at("exercise");
            readBool(exercise, "exercise", "useSkillXpTraining", loaded.exercise.useSkillXpTraining);
            readBool(exercise, "exercise", "useSkillTreeHoldTraining", loaded.exercise.useSkillTreeHoldTraining);
            if (exercise.contains("skills")) {
                parseSkills(exercise.at("skills"), loaded.exercise.skills);
            }
        }

        if (root.contains("body") && root.at("body").is_object()) {
            const auto& body = root.at("body");
            readNumber(body, "body", "maxMorph", loaded.body.maxMorph);
            readNumber(body, "body", "morphCap", loaded.body.morphCap);
            readString(body, "body", "easing", loaded.body.easing);
            readNumber(body, "body", "easingPower", loaded.body.easingPower);
            clampValue(loaded.body.maxMorph, 0.0f, 5.0f);
            clampValue(loaded.body.morphCap, 0.0f, 5.0f);
            clampValue(loaded.body.easingPower, 1.0f, 10.0f);

            if (body.contains("female") && body.at("female").is_object()) {
                parseBodySide(body.at("female"), loaded.body.female, "body.female");
            }
            if (body.contains("male") && body.at("male").is_object()) {
                parseBodySide(body.at("male"), loaded.body.male, "body.male");
            }
        }

        if (root.contains("face") && root.at("face").is_object()) {
            const auto& face = root.at("face");
            readNumber(face, "face", "maxDelta", loaded.face.maxDelta);
            clampValue(loaded.face.maxDelta, 0.0f, 1.0f);
            if (face.contains("fat")) {
                parseFaceWeights(face.at("fat"), loaded.face.fat, "face", "fat");
            }
            if (face.contains("extended")) {
                parseFaceWeights(face.at("extended"), loaded.face.extended, "face", "extended");
            }
        }

        if (root.contains("hud") && root.at("hud").is_object()) {
            const auto& hud = root.at("hud");
            readBool(hud, "hud", "enabled", loaded.hud.showHud);
            readBool(hud, "hud", "showFat", loaded.hud.showFat);
            readBool(hud, "hud", "showMuscle", loaded.hud.showMuscle);
            readNumber(hud, "hud", "labelMode", loaded.hud.labelMode);
            readNumber(hud, "hud", "x", loaded.hud.x);
            readNumber(hud, "hud", "y", loaded.hud.y);
            readNumber(hud, "hud", "scalePercent", loaded.hud.scalePercent);
        }
        clampValue(loaded.hud.labelMode, 0, 1);
        clampValue(loaded.hud.x, 0, 1279);
        clampValue(loaded.hud.y, 0, 719);
        clampValue(loaded.hud.scalePercent, 25, 200);

        if (root.contains("timing") && root.at("timing").is_object()) {
            const auto& timing = root.at("timing");
            readNumber(timing, "timing", "bodyDebounceMs", loaded.timing.bodyDebounceMs);
            readNumber(timing, "timing", "faceThreshold", loaded.timing.faceThreshold);
            readNumber(timing, "timing", "faceMinHours", loaded.timing.faceMinHours);
            readNumber(timing, "timing", "tickSeconds", loaded.timing.tickSeconds);
        }
        clampValue(loaded.timing.bodyDebounceMs, 0, 60000);
        clampValue(loaded.timing.faceThreshold, 0.0f, 1.0f);
        clampValue(loaded.timing.faceMinHours, 0.0f, 720.0f);
        clampValue(loaded.timing.tickSeconds, 0.05f, 60.0f);

        if (root.contains("compat") && root.at("compat").is_object()) {
            const auto& compat = root.at("compat");
            readString(compat, "compat", "pumpingIronPlugin", loaded.compat.pumpingIronPlugin);
            readBool(compat, "compat", "restoreWeightAfterSleep", loaded.compat.restoreWeightAfterSleep);
            readBool(compat, "compat", "obeyRaceMenuOpen", loaded.compat.obeyRaceMenuOpen);
            readBool(compat, "compat", "logMissingMorphs", loaded.compat.logMissingMorphs);
        }

        if (root.contains("npc") && root.at("npc").is_object()) {
            const auto& npc = root.at("npc");
            readBool(npc, "npc", "enabled", loaded.npc.enabled);
            readNumber(npc, "npc", "fatMin", loaded.npc.fatMin);
            readNumber(npc, "npc", "fatMax", loaded.npc.fatMax);
            readNumber(npc, "npc", "muscleMin", loaded.npc.muscleMin);
            readNumber(npc, "npc", "muscleMax", loaded.npc.muscleMax);
        }
        clampValue(loaded.npc.fatMin, 0.0f, 1.0f);
        clampValue(loaded.npc.fatMax, 0.0f, 1.0f);
        clampValue(loaded.npc.muscleMin, 0.0f, 1.0f);
        clampValue(loaded.npc.muscleMax, 0.0f, 1.0f);
        if (loaded.npc.fatMin > loaded.npc.fatMax) {
            std::swap(loaded.npc.fatMin, loaded.npc.fatMax);
        }
        if (loaded.npc.muscleMin > loaded.npc.muscleMax) {
            std::swap(loaded.npc.muscleMin, loaded.npc.muscleMax);
        }

        SKSE::log::info("Config: loaded {} (provider={})", path.string(),
            loaded.food.autoProvider ? "auto" : providerName(loaded.food.provider));
        SKSE::log::info("Config: body female {}+{} sliders, male {}+{} sliders; face {}+{}; npc rolls {} [{:.2f}, {:.2f}] fat [{:.2f}, {:.2f}] muscle",
            loaded.body.female.fat.size(), loaded.body.female.muscle.size(),
            loaded.body.male.fat.size(), loaded.body.male.muscle.size(),
            loaded.face.fat.size(), loaded.face.extended.size(),
            loaded.npc.enabled ? "enabled" : "disabled",
            loaded.npc.fatMin, loaded.npc.fatMax,
            loaded.npc.muscleMin, loaded.npc.muscleMax);

        g_baseConfig = loaded;
        applyMCMOverrides(loaded);
        g_config = std::move(loaded);
        return true;
    }

    bool Config::ResolveProvider()
    {
        const auto detection = detectFoodProvider();
        if (!detection.dataHandlerReady) {
            return false;
        }

        const bool autoDetected = g_baseConfig.food.autoProvider;
        if (g_hasResolvedProvider &&
            g_resolvedAutoProvider == autoDetected &&
            g_resolvedLastSeedLoaded == detection.lastSeedLoaded &&
            g_resolvedSunHelmLoaded == detection.sunHelmLoaded &&
            g_resolvedProvider == g_config.food.provider) {
            return false;
        }

        auto selected = detection.provider;
        if (!autoDetected) {
            selected = g_baseConfig.food.provider;
            const bool configuredLoaded = selected == FoodProvider::kLastSeed
                                              ? detection.lastSeedLoaded
                                              : detection.sunHelmLoaded;
            if (configuredLoaded) {
                // Explicit provider config: its tiers were already applied by Load().
                return false;
            }
            const auto fallback = selected == FoodProvider::kLastSeed
                                      ? FoodProvider::kSunHelm
                                      : FoodProvider::kLastSeed;
            const bool fallbackLoaded = fallback == FoodProvider::kLastSeed
                                            ? detection.lastSeedLoaded
                                            : detection.sunHelmLoaded;
            if (!fallbackLoaded) {
                SKSE::log::warn(
                    "Config: configured provider={} is not loaded and no fallback provider was found",
                    providerName(selected));
                return false;
            }
            SKSE::log::warn("Config: configured provider={} is not loaded; switching to {}",
                providerName(selected), providerName(fallback));
            selected = fallback;
        }

        applyFoodProfile(g_baseConfig.food, selected);

        if (autoDetected && !detection.lastSeedLoaded && !detection.sunHelmLoaded) {
            SKSE::log::warn(
                "Config: no supported survival provider plugin detected "
                "(LastSeed.esp=no, SunHelmSurvival.esp=no); using Last Seed defaults");
        } else if (autoDetected && detection.lastSeedLoaded && detection.sunHelmLoaded) {
            SKSE::log::warn(
                "Config: both LastSeed.esp and SunHelmSurvival.esp are loaded; using lastseed");
        }
        SKSE::log::info(
            "Config: detected survival provider={} (LastSeed.esp loaded={}, SunHelmSurvival.esp loaded={})",
            providerName(selected),
            detection.lastSeedLoaded ? "yes" : "no",
            detection.sunHelmLoaded ? "yes" : "no");

        Config updated = g_baseConfig;
        applyMCMOverrides(updated);
        g_config = std::move(updated);
        g_hasResolvedProvider = true;
        g_resolvedAutoProvider = autoDetected;
        g_resolvedLastSeedLoaded = detection.lastSeedLoaded;
        g_resolvedSunHelmLoaded = detection.sunHelmLoaded;
        g_resolvedProvider = selected;
        return true;
    }

    void Config::ReloadMCM()
    {
        Config updated = g_baseConfig;
        applyMCMOverrides(updated);
        g_config = std::move(updated);
        SKSE::log::info("Config: MCM values reloaded");
    }

    const Config& Config::Get()
    {
        return g_config;
    }
}
