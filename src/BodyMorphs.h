#pragma once

namespace RE
{
    class Actor;
}

namespace DP::BodyMorphs
{
    // Invalidates the cache of applied values for every actor. The next Apply
    // rewrites every slider for our keys.
    void ResetCache();

    // Invalidates the cache of one actor, forcing a full rewrite next time.
    void ResetActorCache(RE::Actor* a_actor);

    // Applies DFM_Fat / DFM_Muscle to an actor. Must be called on the main
    // thread (ideally from an SKSE task). When a_resetKeys is true, any
    // existing keys for this actor are cleared first so values from an old
    // roll cannot linger.
    void ApplyToActor(
        RE::Actor* a_actor,
        float      a_fat,
        float      a_muscle,
        bool       a_resetKeys = false);

    // Applies DFM_Fat / DFM_Muscle to the player.
    void Apply(float a_fat, float a_muscle);

    // Clears only our keys from an actor and updates the body.
    void ClearActor(RE::Actor* a_actor);

    // Clears only our keys from the player and updates the body.
    void Clear();
}
