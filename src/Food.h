#pragma once

namespace RE
{
    class TESForm;
}

namespace DP::Food
{
    [[nodiscard]] bool IsFood(RE::TESForm* a_form);

    // Puntos de saciedad/calorías según la primera tier que coincida.
    // Devuelve 0 si el form no es comida.
    [[nodiscard]] float PointsFor(RE::TESForm* a_form);

    // Muestrea el hambre actual de SunHelm (_SHCurrentHungerLevel). Se llama
    // cada frame para recordar el valor previo a una comida.
    void SampleHunger();

    // Puntos que exceden el hambre restante de SunHelm. Solo estos puntos
    // aumentan la grasa. Si SunHelm no está activo, devuelve todos los puntos
    // (comportamiento clásico para configs propias sin SunHelm).
    [[nodiscard]] float ExcessPointsFor(float a_points);

    // True si el personaje está hambriento/famélico según SunHelm
    // (_SHCurrentHungerLevel >= food.fatLossMinHunger, por defecto 140 =
    // etapa "Hungry"). Sin SunHelm activo devuelve true (fallback clásico).
    [[nodiscard]] bool IsHungryOrWorse();

    // Limpia la muestra de hambre (cambio de partida/carga).
    void ResetHungerSample();

    // Hambre actual de SunHelm, para diagnóstico. Devuelve false si no está activo.
    [[nodiscard]] bool TryGetSunHelmHunger(float& a_out);
}
