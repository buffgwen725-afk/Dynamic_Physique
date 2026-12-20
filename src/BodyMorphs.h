#pragma once

namespace DP::BodyMorphs
{
    // Invalida la caché de valores aplicados. En el siguiente Apply se
    // reescriben todos los sliders de nuestras claves.
    void ResetCache();

    // Aplica DFM_Fat / DFM_Muscle al jugador. Debe llamarse en el hilo
    // principal (idealmente desde una SKSE task).
    void Apply(float a_fat, float a_muscle);

    // Borra únicamente nuestras claves y actualiza el cuerpo.
    void Clear();
}
