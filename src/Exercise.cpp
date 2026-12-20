#include "Exercise.h"

#include "Config.h"

#include <RE/P/PlayerCharacter.h>
#include <SKSE/Logger.h>

#include <algorithm>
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

    float configuredWeight(const std::unordered_map<std::string, float>& a_skills, const char* a_name)
    {
        if (!a_name) {
            return 0.0f;
        }

        if (const auto it = a_skills.find(a_name); it != a_skills.end()) {
            return it->second;
        }

        // Pumping Iron llama "Marksman" a Archery.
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
            // ActorValueOwner es una base secundaria con offset distinto en
            // SE/AE/VR; hay que usar el acceso runtime-aware de CommonLib.
            if (auto* valueOwner = player->AsActorValueOwner()) {
                level = (std::clamp)(valueOwner->GetBaseActorValue(a_actorValue), 0.0f, 100.0f);
            }
        }
        const auto levelFactor = 1.0f + level * 0.005f;

        return (std::clamp)(weight * levelFactor, 0.0f, 10.0f);
    }
}
