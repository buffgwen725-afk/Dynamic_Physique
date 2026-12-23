#pragma once

#include <RE/A/ActorValues.h>

namespace DP::Exercise
{
    // Training points for a skill increase. Returns 0 if the skill is not
    // configured.
    [[nodiscard]] float PointsFor(RE::ActorValue a_actorValue);
}
