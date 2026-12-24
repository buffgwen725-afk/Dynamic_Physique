#include "SkillTraining.h"

#include "Config.h"
#include "Exercise.h"
#include "Food.h"
#include "State.h"
#include "Tick.h"
#include "Widgets.h"

#include <RE/A/Actor.h>
#include <RE/C/Calendar.h>
#include <RE/Offsets_VTABLE.h>
#include <RE/P/PlayerCharacter.h>
#include <REL/Relocation.h>
#include <SKSE/Logger.h>

#include <array>
#include <cstdint>

#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <Windows.h>

namespace
{
    using UseSkillFn = void (*)(RE::PlayerCharacter*, RE::ActorValue, float, RE::TESForm*, RE::SKILL_ACTION);

    UseSkillFn g_originalUseSkill{ nullptr };
    std::array<bool, 256> g_loggedSkillUse{};

    bool isExecutableAddress(std::uintptr_t a_address)
    {
        if (a_address == 0) {
            return false;
        }

        MEMORY_BASIC_INFORMATION info{};
        if (::VirtualQuery(reinterpret_cast<LPCVOID>(a_address), &info, sizeof(info)) == 0) {
            return false;
        }

        if (info.State != MEM_COMMIT) {
            return false;
        }

        constexpr DWORD kExecuteMask =
            PAGE_EXECUTE | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY;
        return (info.Protect & kExecuteMask) != 0;
    }

    double gameHours()
    {
        auto* calendar = RE::Calendar::GetSingleton();
        return calendar ? static_cast<double>(calendar->GetHoursPassed()) : 0.0;
    }

    void hookedUseSkill(
        RE::PlayerCharacter* a_self,
        RE::ActorValue     a_actorValue,
        float              a_points,
        RE::TESForm*       a_advanceObject,
        RE::SKILL_ACTION   a_advanceAction)
    {
        if (g_originalUseSkill) {
            g_originalUseSkill(a_self, a_actorValue, a_points, a_advanceObject, a_advanceAction);
        }

        if (!a_self || a_self != RE::PlayerCharacter::GetSingleton()) {
            return;
        }

        const auto training = DP::Exercise::PointsForSkillUse(a_actorValue, a_points);
        if (training <= 0.0f) {
            return;
        }

        auto& state = DP::State::Get();
        state.AddTraining(training, gameHours(), DP::Food::IsHungryOrWorse());
        DP::Tick::MarkBodyDirty();
        DP::Widgets::Refresh();

        const auto avIndex = static_cast<std::size_t>(a_actorValue);
        if (avIndex < g_loggedSkillUse.size() && !g_loggedSkillUse[avIndex]) {
            g_loggedSkillUse[avIndex] = true;
            SKSE::log::info(
                "SkillTraining: first XP use av={} baseXp={:.2f} -> +{:.4f} training (pendingMuscle={:.4f})",
                static_cast<int>(a_actorValue), a_points, training, state.PendingMuscle());
        } else {
            SKSE::log::debug(
                "Events: skill XP training av={} baseXp={:.2f} +{:.4f} points (pendingMuscle={:.4f})",
                static_cast<int>(a_actorValue), a_points, training, state.PendingMuscle());
        }
    }
}

namespace DP::SkillTraining
{
    void Install()
    {
        if (g_originalUseSkill) {
            return;
        }

        // PlayerCharacter::UseSkill is at slot 0xF7 on SE/AE and 0xF9 on VR.
        const auto index = REL::Module::IsVR() ? 0xF9 : 0xF7;
        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
        const auto slot = vtable.address() + sizeof(void*) * index;
        const auto current = *reinterpret_cast<std::uintptr_t*>(slot);
        if (!isExecutableAddress(current)) {
            SKSE::log::error(
                "SkillTraining: PlayerCharacter::UseSkill slot 0x{:X} does not point to executable code ({:X}); hook cancelled",
                index, current);
            return;
        }

        g_originalUseSkill = reinterpret_cast<UseSkillFn>(vtable.write_vfunc(index, hookedUseSkill));
        SKSE::log::info(
            "SkillTraining: PlayerCharacter::UseSkill hook installed (slot 0x{:X}, {})",
            index, REL::Module::IsVR() ? "VR" : "SE/AE");
    }
}
