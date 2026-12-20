#pragma once

namespace DP::FaceMorphs
{
    // Aplica los deltas de cara configurados sobre los 19 morphs vanilla.
    // Solo se llama en límites (sueño, espera, cierre de RaceMenu, carga).
    void Apply(float a_fat);

    // Quita nuestro delta de la cara sin tocar el resto del preset.
    void Clear();

    // Fuerza un rebuild del NiNode del jugador (cara/cuerpo).
    void QueueNiNodeUpdate();

    // Olvida los valores aplicados; se usa al cargar una partida.
    void ResetCache();
}
