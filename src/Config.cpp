#include "Config.h"

#include "third_party/json.hpp"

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

    bool applyMCMOverrides(DP::Config& a_config)
    {
        IniMap values;
        const auto userPath = std::filesystem::path{ "Data/MCM/Settings/DynamicPhysique.ini" };

        const auto user = readIniFile(userPath);
        if (user.empty()) {
            // El JSON es la fuente por defecto. MCM solo manda cuando el
            // usuario ya guardó valores en MCM/Settings.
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
                    SKSE::log::warn("Config: valor MCM inválido {}.{}='{}'", a_section, a_key, *value);
                }
            }
        };

        const auto applyInt = [&](const char* a_section, const char* a_key, int& a_target, int a_min, int a_max) {
            if (const auto* value = iniValue(values, a_section, a_key)) {
                try {
                    a_target = (std::clamp)(static_cast<int>(std::lround(std::stof(*value))), a_min, a_max);
                    ++applied;
                } catch (const std::exception&) {
                    SKSE::log::warn("Config: valor MCM inválido {}.{}='{}'", a_section, a_key, *value);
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
                    SKSE::log::warn("Config: bool MCM inválido {}.{}='{}'", a_section, a_key, *value);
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
                    SKSE::log::warn("Config: valor MCM inválido Food.{}='{}'", a_key, *value);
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
                    SKSE::log::warn("Config: valor MCM inválido Exercise.{}='{}'", a_key, *value);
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

        applyFloat("Food", "fDefaultPoints", a_config.food.defaultPoints, 0.0f, 5000.0f);
        applyFloat("Food", "fFatLossMinHunger", a_config.food.fatLossMinHunger, 0.0f, 5000.0f);
        applyTier("fLightPoints", "light");
        applyTier("fMediumPoints", "medium");
        applyTier("fHeavyPoints", "heavy");
        applyTier("fSoupPoints", "soup");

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

        if (applied > 0) {
            SKSE::log::info("Config: {} valores aplicados desde MCM", applied);
        }
        return applied > 0;
    }

    void warnType(const char* a_section, const char* a_key)
    {
        SKSE::log::warn("Config: tipo inválido en {}.{}; se usa el valor por defecto", a_section, a_key);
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

        a_config.food.provider = FoodProvider::kSunHelm;
        a_config.food.defaultPoints = 0.0f;
        a_config.food.fatLossMinHunger = 140.0f;
        a_config.food.tiers = {
            { "light", 40.0f, "", { "_SH_LightFoodKeyword" }, { "_SHFoodLightList" } },
            { "medium", 75.0f, "", { "_SH_MediumFoodKeyword" }, { "_SHFoodMediumList" } },
            { "heavy", 125.0f, "", { "_SH_HeavyFoodKeyword" }, { "_SHFoodHeavyList" } },
            { "soup", 75.0f, "", { "_SH_SoupKeyword" }, { "_SHSoupList" } }
        };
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

        // Grasa femenina: rango realista (no glamazon) basado en "Chubby
        // Belly": cintura/barriga, Chubby* en piernas/brazos/glúteos, muslos,
        // pantorrillas, brazos y espalda. Sin sliders de pecho graso ni curvas
        // estilizadas de glúteos/caderas.
        a_config.body.female.fat = {
            { "ChubbyWaist", 0.60f },
            { "ChubbyLegs", 0.85f },
            { "ChubbyButt", 0.55f },
            { "ChubbyArms", 0.75f },
            { "Waist", 0.70f },
            { "WideWaistLine", 0.25f },
            { "Belly", 0.50f },
            { "BigBelly", 0.35f },
            { "BellyFrontUpFat_v2", 0.28f },
            { "BellyFrontDownFat_v2", 0.25f },
            { "BellySideUpFat_v2", 0.15f },
            { "BellySideDownFat_v2", 0.15f },
            { "BellyUnder_v2", 0.12f },
            { "Hips", 0.35f },
            { "Butt", 0.25f },
            { "ButtSaggy_v2", 0.20f },
            { "Thighs", 0.30f },
            { "ThighOutsideThicc_v2", 0.15f },
            { "CalfSize", 0.25f },
            { "CalfFBThicc_v2", 0.20f },
            { "CalfSmooth", 0.12f },
            { "Arms", 0.25f },
            { "Back", 0.15f },
            { "BackWing_v2", 0.15f },
            { "BigTorso", 0.22f }
        };
        // Músculo femenino: rango atlético realista (no glamazon) basado en
        // "TRBC2 - Muscle Mother" pero con pesos moderados: 3BA Muscle*,
        // pectorales musculares, brazos/antebrazos, piernas, pantorrillas,
        // glúteos y espalda. Sin pecho graso ni curvas exageradas.
        a_config.body.female.muscle = {
            { "MuscleAbs", 0.55f },
            { "MuscleMoreAbs_v2", 0.25f },
            { "MuscleArms", 0.55f },
            { "MuscleMoreArms_v2", 0.25f },
            { "Arms", 0.10f },
            { "MusclePecs", 0.35f },
            { "ForearmSize", 0.20f },
            { "MuscleLegs", 0.55f },
            { "MuscleMoreLegs_v2", 0.25f },
            { "Thighs", 0.15f },
            { "ThighOutsideThicc_v2", 0.10f },
            { "CalfSize", 0.20f },
            { "CalfFBThicc_v2", 0.12f },
            { "MuscleButt", 0.35f },
            { "MuscleBack_v2", 0.45f }
        };
        // Grasa masculina: preset "HIMBO PAU Bola V5" (Chubby, barriga suave,
        // cintura, torso, espalda, glúteos, muslos y pecho suave) con apoyo
        // moderado de barriga/costados y flats para el aspecto tapado.
        a_config.body.male.fat = {
            { "Chubby", 0.90f },
            { "BellySmooth", 0.75f },
            { "TorsoLower", 0.70f },
            { "TorsoMass", 0.70f },
            { "TorsoMassSmooth", 0.40f },
            { "TorsoWidth", 0.35f },
            { "TorsoHipLarge", 0.35f },
            { "TorsoHipSmooth", 0.15f },
            { "TorsoBackCenter", 0.30f },
            { "TorsoBackSlope", 0.15f },
            { "TorsoBackShape", 0.15f },
            { "TorsoBackSize", 0.20f },
            { "TorsoBelly", 0.55f },
            { "TorsoBellyChub", 0.40f },
            { "TorsoBellyLHandles", 0.35f },
            { "BellyPot", 0.15f },
            { "BellyRounder", 0.15f },
            { "BodyMass", 0.30f },
            { "LegsChubby", 0.45f },
            { "LegsSize", 0.20f },
            { "LegsFemurBack", 0.30f },
            { "ButtSaggy", 0.40f },
            { "ButtSide", 0.35f },
            { "ButtCenterPush", 0.20f },
            { "ButtBooty", 0.30f },
            { "BubbleButt", 0.15f },
            { "ButtRoundy", 0.12f },
            { "PecsSaggy", 0.45f },
            { "PecsCrease", 0.20f },
            { "PecsPosH", 0.15f },
            { "TorsoFlatAbs", 0.30f },
            { "PecsFlatten", 0.25f }
        };
        // Músculo masculino: preset "HIMBO PAU Medium V Shape" (pectorales,
        // brazos/deltos/trapecios, espalda/serratus/oblicuos, V-line, glúteos,
        // muslos y pantorrillas) más la capa general Muscle.
        a_config.body.male.muscle = {
            { "Muscle", 0.75f },
            { "PecsMass", 0.50f },
            { "PecsSize", 0.45f },
            { "PecsClavicle", 0.25f },
            { "PecsWidth", 0.30f },
            { "PecsPush", 0.20f },
            { "PecsSide", 0.20f },
            { "PecsMinor", 0.20f },
            { "PecsCrease", 0.15f },
            { "ArmsBiceps", 0.80f },
            { "ArmsBicepsBack", 0.25f },
            { "ArmsSide", 0.30f },
            { "ArmsBrachio", 0.20f },
            { "ArmsDelts", 0.70f },
            { "ArmsDeltsShape", 0.30f },
            { "ArmsDeltsLower", 0.30f },
            { "ArmsDeltsUpper", 0.20f },
            { "ArmsDeltsBack", 0.15f },
            { "ArmsShoulders", 0.15f },
            { "ArmsTrapsMeat", 0.55f },
            { "ArmsTrapsPush", 0.35f },
            { "ArmsTrapsValleys", 0.30f },
            { "ArmsFore", 0.45f },
            { "TorsoShoulderInc", 0.25f },
            { "TorsoMass", 0.25f },
            { "TorsoSterDepth", 0.30f },
            { "TorsoSterWidth", 0.30f },
            { "TorsoBackDefinition", 0.35f },
            { "TorsoBackSerratusMid", 0.70f },
            { "TorsoBackObliques", 0.40f },
            { "TorsoBackSize", 0.30f },
            { "TorsoBackShape", 0.25f },
            { "TorsoVLine", 0.55f },
            { "ButtCurve", 0.25f },
            { "ButtBooty", 0.15f },
            { "LegsThigh", 0.45f },
            { "LegsSize", 0.25f },
            { "LegsGlutes", 0.45f },
            { "LegsFemurLower", 0.15f },
            { "LegsCalfSize", 0.25f },
            { "LegsCalfWidth", 0.30f },
            { "LegsCalfUpper", 0.15f },
            { "LegsCalfLower", 0.15f }
        };
        a_config.face.maxDelta = 0.5f;

        a_config.face.fat = {
            { "NoseLongShort", 0.10f },
            { "NoseUpDown", 0.10f },
            { "JawUpDown", 0.15f },
            { "JawNarrowWide", 0.35f },
            { "JawForwardBack", 0.20f },
            { "CheeksUpDown", 0.45f },
            { "CheeksForwardBack", 0.30f },
            { "EyesUpDown", 0.10f },
            { "EyesInOut", 0.12f },
            { "BrowsUpDown", 0.12f },
            { "BrowsInOut", 0.08f },
            { "BrowsForwardBack", 0.10f },
            { "LipsUpDown", 0.12f },
            { "LipsInOut", 0.22f },
            { "ChinNarrowWide", 0.30f },
            { "ChinUpDown", 0.15f },
            { "ChinUnderbiteOverbite", 0.12f },
            { "EyesForwardBack", 0.08f }
        };

        a_config.face.extended = {
            { "RANs_Weight", 0.55f },
            { "CME_CheeksBlow", 0.55f },
            { "CME_CheeksWidth", 0.35f },
            { "CME_CheeksBoneInOut", 0.25f },
            { "CME_JawWidth", 0.35f },
            { "CME_JawBackForward", 0.20f },
            { "CME_ChinWidth", 0.30f },
            { "CME_ChinBackForward", 0.15f },
            { "CME_UnderChinSlope", 0.35f },
            { "CME_MouthWidth", 0.15f },
            { "CME_UpperLipHeight", 0.20f },
            { "CME_LowerLipHeight", 0.20f },
            { "NSK_CheekShape", 0.35f },
            { "NSK_JawShape", 0.30f },
            { "NSK_LipThickness", 0.30f },
            { "NSK_MouthWidth", 0.15f },
            { "EFM_Cheek_Width", 0.35f },
            { "EFM_Cheek_Depth", 0.35f },
            { "EFM_Cheek_Shape", 0.35f },
            { "EFM_Cheek_Height", 0.15f },
            { "EFM_Jaw_Width", 0.30f },
            { "EFM_Jaw_Shape", 0.25f },
            { "EFM_Jaw_Depth", 0.15f },
            { "EFM_Jaw_Height", 0.10f },
            { "EFM_Chin_Width", 0.30f },
            { "EFM_Chin_Shape", 0.25f },
            { "EFM_Chin_Depth", 0.15f },
            { "EFM_Chin_Height", 0.10f },
            { "EFM_Lip_Upper_Thickness", 0.30f },
            { "EFM_Lip_Lower_Thickness", 0.30f },
            { "EFM_Lip_Width", 0.15f },
            { "EFM_Face_Depth", 0.20f },
            { "EFM_Face_Height", 0.10f },
            { "EFM_Nose_Width", 0.10f },
            { "EFM_Nose_Tip_Width", 0.10f },
            { "EFM_Nose_Wing_Width", 0.10f },
            { "EFM_Brow_Thickness", 0.10f },
            { "EFM_Brow_Height", 0.08f }
        };

        a_config.timing = TimingSettings{};

        a_config.compat = CompatSettings{};
    }

    std::filesystem::path Config::Path()
    {
        return std::filesystem::path{ "Data/SKSE/Plugins/DynamicPhysique/config.json" };
    }

    bool Config::Load()
    {
        Config loaded;
        ApplyDefaults(loaded);

        const auto path = Path();
        std::ifstream file(path);
        if (!file) {
            SKSE::log::warn("Config: no se encontró {}; se usan los valores por defecto",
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
            SKSE::log::error("Config: error parseando {}: {}", path.string(), e.what());
            g_baseConfig = loaded;
            applyMCMOverrides(loaded);
            g_config = std::move(loaded);
            return false;
        }

        if (!root.is_object()) {
            SKSE::log::error("Config: la raíz de {} no es un objeto JSON", path.string());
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

        if (root.contains("food") && root.at("food").is_object()) {
            const auto& food = root.at("food");
            if (food.contains("provider") && food.at("provider").is_string()) {
                const auto provider = food.at("provider").get<std::string>();
                if (provider == "lastseed" || provider == "last_seed" || provider == "LastSeed") {
                    loaded.food.provider = FoodProvider::kLastSeed;
                } else if (provider == "sunhelm" || provider == "SunHelm") {
                    loaded.food.provider = FoodProvider::kSunHelm;
                } else {
                    SKSE::log::warn("Config: food.provider desconocido '{}'; se usa sunhelm", provider);
                }
            }
            readNumber(food, "food", "defaultPoints", loaded.food.defaultPoints);
            readNumber(food, "food", "fatLossMinHunger", loaded.food.fatLossMinHunger);
            clampValue(loaded.food.defaultPoints, 0.0f, 5000.0f);
            clampValue(loaded.food.fatLossMinHunger, 0.0f, 5000.0f);
            if (food.contains("tiers")) {
                parseTiers(food.at("tiers"), loaded.food.tiers);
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

        SKSE::log::info("Config: cargado {} (provider={})", path.string(),
            loaded.food.provider == FoodProvider::kLastSeed ? "lastseed" : "sunhelm");
        SKSE::log::info("Config: body female {}+{} sliders, male {}+{} sliders; face {}+{}",
            loaded.body.female.fat.size(), loaded.body.female.muscle.size(),
            loaded.body.male.fat.size(), loaded.body.male.muscle.size(),
            loaded.face.fat.size(), loaded.face.extended.size());

        g_baseConfig = loaded;
        applyMCMOverrides(loaded);
        g_config = std::move(loaded);
        return true;
    }

    void Config::ReloadMCM()
    {
        Config updated = g_baseConfig;
        applyMCMOverrides(updated);
        g_config = std::move(updated);
        SKSE::log::info("Config: valores MCM recargados");
    }

    const Config& Config::Get()
    {
        return g_config;
    }
}
