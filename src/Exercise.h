#pragma once

#include <RE/A/ActorValues.h>

namespace DP::Exercise
{
    // Training points for a skill increase (skill-up mode). Returns 0 if the
    // skill is not configured.
    [[nodiscard]] float PointsFor(RE::ActorValue a_actorValue);

    // Training points for a skill-use XP grant (XP mode). Converts the engine's
    // base XP into the equivalent fraction of a skill level-up, so progression
    // continues even at skill level 100.
    [[nodiscard]] float PointsForSkillUse(RE::ActorValue a_actorValue, float a_baseXp);

    // Optional Skill Tree Hold (SkillTreeHold.dll) compatibility. Tree indices
    // are STH::T values from Skill Tree Hold 0.5.67; only physical training
    // trees are mapped. Each STH tree level needs 6 * level^2 + 40 XP.
    [[nodiscard]] bool  IsSkillTreeHoldTree(int a_tree);
    [[nodiscard]] const char* SkillTreeHoldTreeName(int a_tree);

    // Continuous STH tree XP (XP mode), where a_effectiveXp is the XP returned
    // by STH's Engine::Grant after its own pace/multiplier adjustments.
    [[nodiscard]] float PointsForSkillTreeHoldXp(int a_tree, double a_effectiveXp, int a_oldLevel);

    // STH tree level-up (skill-up mode).
    [[nodiscard]] float PointsForSkillTreeHoldLevel(int a_tree, int a_newLevel, int a_levelsGained);
}
