#include "Exercise.h"

#include "Config.h"

#include <RE/A/ActorValueInfo.h>
#include <RE/A/ActorValueList.h>
#include <RE/G/GameSettingCollection.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/S/Setting.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <cmath>
#include <string_view>

namespace
{
    const char* actorValueName(RE::ActorValue a_actorValue)
    {
        using AV = RE::ActorValue;
        switch (a_actorValue) {
        case AV::kOneHanded:
            return "OneHanded";
        case AV::kTwoHanded:
            return "TwoHanded";
        case AV::kBlock:
            return "Block";
        case AV::kHeavyArmor:
            return "HeavyArmor";
        case AV::kLightArmor:
            return "LightArmor";
        case AV::kSmithing:
            return "Smithing";
        case AV::kArchery:
            return "Archery";
        default:
            return nullptr;
        }
    }

    float skillUseCurve()
    {
        if (auto* collection = RE::GameSettingCollection::GetSingleton()) {
            if (auto* setting = collection->GetSetting("fSkillUseCurve");
                setting && setting->GetType() == RE::Setting::Type::kFloat) {
                return (std::clamp)(setting->data.f, 1.0f, 3.0f);
            }
        }
        return 1.95f;
    }

    float configuredWeight(const std::unordered_map<std::string, float>& a_skills, const char* a_name)
    {
        if (!a_name) {
            return 0.0f;
        }

        if (const auto it = a_skills.find(a_name); it != a_skills.end()) {
            return it->second;
        }

        // Pumping Iron calls Archery "Marksman".
        if (std::string_view{ a_name } == "Archery") {
            if (const auto it = a_skills.find("Marksman"); it != a_skills.end()) {
                return it->second;
            }
        }

        return 0.0f;
    }
}

namespace DP::Exercise
{
    float PointsFor(RE::ActorValue a_actorValue)
    {
        const auto& skills = Config::Get().exercise.skills;
        const auto weight = configuredWeight(skills, actorValueName(a_actorValue));
        if (weight <= 0.0f) {
            return 0.0f;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        float level = 0.0f;
        if (player) {
            // ActorValueOwner is a secondary base with a different offset on
            // SE/AE/VR; use CommonLib's runtime-aware accessor.
            if (auto* valueOwner = player->AsActorValueOwner()) {
                level = (std::clamp)(valueOwner->GetBaseActorValue(a_actorValue), 0.0f, 100.0f);
            }
        }
        const auto levelFactor = 1.0f + level * 0.005f;

        return (std::clamp)(weight * levelFactor, 0.0f, 10.0f);
    }
}

namespace DP::Exercise
{
    float PointsForSkillUse(RE::ActorValue a_actorValue, float a_baseXp)
    {
        if (!Config::Get().exercise.useSkillXpTraining || a_baseXp <= 0.0f) {
            return 0.0f;
        }

        const auto& skills = Config::Get().exercise.skills;
        const auto weight = configuredWeight(skills, actorValueName(a_actorValue));
        if (weight <= 0.0f) {
            return 0.0f;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return 0.0f;
        }

        float level = 0.0f;
        if (auto* valueOwner = player->AsActorValueOwner()) {
            level = (std::clamp)(valueOwner->GetBaseActorValue(a_actorValue), 0.0f, 100.0f);
        }

        auto* info = RE::ActorValueList::GetActorValueInfo(a_actorValue);
        if (!info || !info->skill) {
            return 0.0f;
        }
        const auto& skill = *info->skill;

        const auto xpGain = skill.useMult * a_baseXp + skill.offsetMult;
        if (xpGain <= 0.0f) {
            return 0.0f;
        }

        const auto curve = skillUseCurve();
        const auto effectiveLevel = (std::max)(1.0f, level);
        const auto xpNeeded = (std::max)(
            1.0f, skill.improveMult * std::pow(effectiveLevel, curve) + skill.improveOffset);
        const auto levelFactor = 1.0f + level * 0.005f;
        const auto pointsPerLevel = (std::clamp)(weight * levelFactor, 0.0f, 10.0f);
        const auto progress = xpGain / xpNeeded;

        return (std::clamp)(pointsPerLevel * progress, 0.0f, 10.0f);
    }
}
