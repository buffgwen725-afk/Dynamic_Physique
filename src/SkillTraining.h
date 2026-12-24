#pragma once

namespace DP::SkillTraining
{
    // Hooks PlayerCharacter::UseSkill (vanilla skill XP).
    void Install();

    // Optional Skill Tree Hold compatibility: hooks SkillTreeHold.dll's
    // Engine::Grant when the module is loaded. Safe to call more than once and
    // after module load (kPostPostLoad / kDataLoaded).
    void InstallSkillTreeHold();

    [[nodiscard]] bool IsSkillTreeHoldLoaded() noexcept;
    [[nodiscard]] bool IsSkillTreeHoldHookInstalled() noexcept;

    // True when the Skill Tree Hold hook is installed and the MCM toggle is on.
    // In this state Skill Tree Hold tree XP replaces vanilla skill XP training
    // to avoid counting the same action twice.
    [[nodiscard]] bool IsSkillTreeHoldTrainingActive() noexcept;
}
