#pragma once

namespace DP::FaceMorphs
{
    // Applies the configured face deltas over the 19 vanilla morphs.
    // Only called at boundaries (sleep, wait, RaceMenu close, load).
    void Apply(float a_fat);

    // Removes our face delta without touching the rest of the preset.
    void Clear();

    // Forces a rebuild of the player's NiNode (face/body).
    void QueueNiNodeUpdate();

    // Forgets applied values; used when loading a save.
    void ResetCache();
}
