#pragma once

namespace RE
{
    class TESForm;
}

namespace DP::Food
{
    [[nodiscard]] bool IsFood(RE::TESForm* a_form);

    // Puntos de comida según el proveedor configurado (SunHelm o Last Seed).
    // Devuelve 0 si el form no es comida o no aporta puntos.
    [[nodiscard]] float PointsFor(RE::TESForm* a_form);

    // Muestrea el hambre actual del proveedor activo. Se llama cada frame
    // para recordar el valor previo a una comida.
    void SampleHunger();

    // Puntos que exceden el hambre restante. Solo estos puntos aumentan la
    // grasa. Si el proveedor no está activo, devuelve todos los puntos
    // (comportamiento clásico para configs propias sin mod de supervivencia).
    [[nodiscard]] float ExcessPointsFor(float a_points);

    // True si el personaje está hambriento/famélico según el proveedor
    // (hambre >= food.fatLossMinHunger). Sin proveedor activo devuelve true
    // (fallback clásico).
    [[nodiscard]] bool IsHungryOrWorse();

    // Limpia la muestra de hambre (cambio de partida/carga).
    void ResetHungerSample();

    // Hambre actual del proveedor activo, para diagnóstico.
    // Devuelve false si no está activo.
    [[nodiscard]] bool TryGetHunger(float& a_out);

    // Nivel de hambre de Last Seed (0-5), para diagnóstico.
    // Devuelve false si el proveedor activo no lo expone o no está activo.
    [[nodiscard]] bool TryGetHungerLevel(int& a_out);
}
