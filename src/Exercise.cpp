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

namespace
{
    using AVC = RE::ActorValue;

    struct SkillTreeHoldTreeMapping
    {
        int         tree;
        const char* name;
        const char* weight;
        bool        splitOneTwoHanded;
    };

    // STH::T order from Skill Tree Hold 0.5.67. Only training-relevant trees
    // are mapped; magic, stealth, social, exploration, faith and guild trees
    // do not add muscle.
    constexpr SkillTreeHoldTreeMapping kSkillTreeHoldMappings[] = {
        { 0, "Blademaster", nullptr, true },
        { 1, "Axeman", nullptr, true },
        { 2, "Crusher", nullptr, true },
        { 3, "Knife Fighter", "OneHanded", false },
        { 4, "Dual Wielder", "OneHanded", false },
        { 5, "Bowman", "Archery", false },
        { 6, "Crossbowman", "Archery", false },
        { 7, "Shieldbearer", "Block", false },
        { 8, "Brawler", "OneHanded", false },
        { 9, "Juggernaut", "HeavyArmor", false },
        { 10, "Skirmisher", "LightArmor", false },
        { 11, "Athlete", "LightArmor", false },
        { 30, "Blacksmith", "Smithing", false }
    };

    const SkillTreeHoldTreeMapping* findSkillTreeHoldMapping(int a_tree)
    {
        for (const auto& mapping : kSkillTreeHoldMappings) {
            if (mapping.tree == a_tree) {
                return &mapping;
            }
        }
        return nullptr;
    }

    float skillTreeHoldWeight(int a_tree)
    {
        const auto* mapping = findSkillTreeHoldMapping(a_tree);
        if (!mapping) {
            return 0.0f;
        }

        const auto& skills = DP::Config::Get().exercise.skills;
        if (mapping->splitOneTwoHanded) {
            const auto oneHanded = configuredWeight(skills, "OneHanded");
            const auto twoHanded = configuredWeight(skills, "TwoHanded");
            return 0.5f * (oneHanded + twoHanded);
        }

        return configuredWeight(skills, mapping->weight);
    }

    // STH::Engine::Grant computes the next level threshold as
    // pow(level, 2.0) * 6.0 + 40.0.
    double skillTreeHoldXpNeeded(int a_level)
    {
        const auto level = static_cast<double>((std::max)(0, a_level));
        return 6.0 * level * level + 40.0;
    }

    float skillTreeHoldLevelFactor(int a_level)
    {
        const auto cappedLevel = static_cast<float>((std::clamp)(a_level, 0, 100));
        return 1.0f + cappedLevel * 0.005f;
    }
}

namespace DP::Exercise
{
    bool IsSkillTreeHoldTree(int a_tree)
    {
        return findSkillTreeHoldMapping(a_tree) != nullptr;
    }

    const char* SkillTreeHoldTreeName(int a_tree)
    {
        const auto* mapping = findSkillTreeHoldMapping(a_tree);
        return mapping ? mapping->name : "Unknown";
    }

    float PointsForSkillTreeHoldXp(int a_tree, double a_effectiveXp, int a_oldLevel)
    {
        if (a_effectiveXp <= 0.0) {
            return 0.0f;
        }

        const auto weight = skillTreeHoldWeight(a_tree);
        if (weight <= 0.0f) {
            return 0.0f;
        }

        auto remaining = a_effectiveXp;
        auto level = (std::clamp)(a_oldLevel, 0, 10000);
        double equivalentLevels = 0.0;

        // Sum each crossed tree level plus the fraction of the next one.
        for (int step = 0; step < 4096 && remaining > 0.0 && level < 10000; ++step) {
            const auto needed = skillTreeHoldXpNeeded(level);
            if (remaining >= needed) {
                remaining -= needed;
                equivalentLevels += 1.0;
                ++level;
            } else {
                equivalentLevels += remaining / needed;
                remaining = 0.0;
            }
        }

        const auto pointsPerLevel = weight * skillTreeHoldLevelFactor(a_oldLevel);
        return (std::clamp)(pointsPerLevel * static_cast<float>(equivalentLevels), 0.0f, 10.0f);
    }

    float PointsForSkillTreeHoldLevel(int a_tree, int a_newLevel, int a_levelsGained)
    {
        if (a_levelsGained <= 0) {
            return 0.0f;
        }

        const auto weight = skillTreeHoldWeight(a_tree);
        if (weight <= 0.0f) {
            return 0.0f;
        }

        const auto pointsPerLevel = weight * skillTreeHoldLevelFactor(a_newLevel);
        return (std::clamp)(pointsPerLevel * static_cast<float>(a_levelsGained), 0.0f, 10.0f);
    }
}
