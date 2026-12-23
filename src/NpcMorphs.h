#pragma once

#include <cstddef>
#include <cstdint>
#include <map>

namespace RE
{
    class Actor;
    class TESForm;
    class TESNPC;
    class TESObjectCELL;

    namespace BSScript
    {
        class IVirtualMachine;
    }
}

namespace DP::NpcMorphs
{
    struct Roll
    {
        float fat{ 0.0f };
        float muscle{ 0.0f };
    };

    using RollMap = std::map<std::uint32_t, Roll>;

    // Persistent roll table.
    [[nodiscard]] RollMap SnapshotRolls();
    void RestoreRolls(const RollMap& a_rolls);
    void Reset();

    // Session lifecycle. OnGameLoaded starts the global roll for any humanoid
    // NPC base that does not have a saved roll yet and schedules loaded actors
    // to receive their morphs.
    void OnGameLoaded();
    void OnConfigReload();
    void RerollAll();

    // Registers the DPH_Native.RerollNpcs Papyrus function.
    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm);

    // Called from the player update tick while gameplay is active.
    void Tick();

    // Actor/cell events.
    void OnActorAttached(RE::Actor* a_actor);
    void OnActorDetached(RE::Actor* a_actor);
    void OnCellLoaded(RE::TESObjectCELL* a_cell);
    void OnObodyApply(RE::TESForm* a_sender);

    // Applies the saved (or lazily rolled) values to one actor.
    [[nodiscard]] bool TryApplyToActor(RE::Actor* a_actor);

    // Removes DFM_Fat/DFM_Muscle from loaded NPCs (debug/disable).
    void ClearLoadedMorphs();

    [[nodiscard]] bool IsHumanoidBase(const RE::TESNPC* a_base);
    [[nodiscard]] bool FindRoll(std::uint32_t a_baseID, Roll& a_out);
    [[nodiscard]] std::size_t RollCount();
    [[nodiscard]] std::size_t AppliedActorCount();
    [[nodiscard]] bool IsActorApplied(std::uint32_t a_actorID);
    [[nodiscard]] bool RollJobActive();
}
