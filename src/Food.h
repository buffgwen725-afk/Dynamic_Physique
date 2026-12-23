#pragma once

namespace RE
{
    class TESForm;
}

namespace DP::Food
{
    [[nodiscard]] bool IsFood(RE::TESForm* a_form);

    // Food points for the detected provider (SunHelm or Last Seed).
    // Returns 0 if the form is not food or provides no points.
    [[nodiscard]] float PointsFor(RE::TESForm* a_form);

    // Samples the active provider's current hunger. Called every frame to
    // remember the value before a meal.
    void SampleHunger();

    // Points exceeding remaining hunger. Only these points increase fat.
    // If the provider is not active, returns all points (classic behaviour
    // for custom configs without a survival mod).
    [[nodiscard]] float ExcessPointsFor(float a_points);

    // True if the character is hungry or worse according to the provider
    // (hunger >= food.fatLossMinHunger). With no active provider returns true
    // (classic fallback).
    [[nodiscard]] bool IsHungryOrWorse();

    // Clears the hunger sample (new game/load).
    void ResetHungerSample();

    // Active provider's current hunger, for diagnostics.
    // Returns false if it is not active.
    [[nodiscard]] bool TryGetHunger(float& a_out);

    // Last Seed hunger level (0-5), for diagnostics.
    // Returns false if the active provider does not expose it or is inactive.
    [[nodiscard]] bool TryGetHungerLevel(int& a_out);

    // Dependency diagnostics for the MCM status page.
    [[nodiscard]] bool IsLastSeedLoaded();
    [[nodiscard]] bool IsLastSeedActive();
    [[nodiscard]] bool IsSunHelmLoaded();
    [[nodiscard]] bool IsSunHelmActive();
}
