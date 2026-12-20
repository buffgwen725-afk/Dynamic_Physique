#pragma once

#include <RE/A/ActorValues.h>

namespace DP::Exercise
{
    // Puntos de entrenamiento para una subida de skill. Devuelve 0 si la
    // skill no está configurada.
    [[nodiscard]] float PointsFor(RE::ActorValue a_actorValue);
}
