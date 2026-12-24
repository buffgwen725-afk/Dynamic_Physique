#pragma once

#include <RE/A/ActorValues.h>

namespace DP::Exercise
{
    // Training points for a skill increase (skill-up mode). Returns 0 if the
    // skill is not configured.
    [[nodiscard]] float PointsFor(RE::ActorValue a_actorValue);

    // Training points for a skill-use XP grant (XP mode). Converts the engine's
    // base XP into the equivalent fraction of a skill level-up, so progression
    // continues even at skill level 100.
    [[nodiscard]] float PointsForSkillUse(RE::ActorValue a_actorValue, float a_baseXp);
}
