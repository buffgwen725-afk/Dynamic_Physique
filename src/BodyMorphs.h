#pragma once

namespace DP::BodyMorphs
{
    // Invalidates the cache of applied values. The next Apply rewrites
    // every slider for our keys.
    void ResetCache();

    // Applies DFM_Fat / DFM_Muscle to the player. Must be called on the main
    // thread (ideally from an SKSE task).
    void Apply(float a_fat, float a_muscle);

    // Clears only our keys and updates the body.
    void Clear();
}
