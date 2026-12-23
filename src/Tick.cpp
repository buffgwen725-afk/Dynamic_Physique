#include "Tick.h"

#include "BodyMorphs.h"
#include "Config.h"
#include "FaceMorphs.h"
#include "Food.h"
#include "NpcMorphs.h"
#include "State.h"
#include "Widgets.h"

#include <RE/C/Calendar.h>
#include <RE/Offsets_VTABLE.h>
#include <RE/P/PlayerCharacter.h>
#include <REL/Relocation.h>
#include <SKSE/API.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>

#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <Windows.h>

namespace
{
    using UpdateFn = void (*)(RE::PlayerCharacter*, float);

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

    UpdateFn g_originalUpdate{ nullptr };

    std::atomic<bool> g_bodyDirty{ true };
    std::atomic<bool> g_faceDirty{ true };
    std::atomic<bool> g_applyQueued{ false };
    std::atomic<bool> g_raceMenuOpen{ false };

    std::chrono::steady_clock::time_point g_lastTick{};
    std::chrono::steady_clock::time_point g_lastBodyApply{};
    double g_lastFaceGameHours{ -1.0 };

    bool shouldTick()
    {
        const auto now = std::chrono::steady_clock::now();
        const auto seconds = (std::max)(0.05f, DP::Config::Get().timing.tickSeconds);
        const auto interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<float>(seconds));

        if (g_lastTick.time_since_epoch().count() != 0 && now - g_lastTick < interval) {
            return false;
        }

        g_lastTick = now;
        return true;
    }

    void applyTask()
    {
        g_applyQueued.store(false, std::memory_order_relaxed);

        if (g_raceMenuOpen.load(std::memory_order_relaxed) &&
            DP::Config::Get().compat.obeyRaceMenuOpen) {
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Is3DLoaded()) {
            return;
        }

        const auto& state = DP::State::Get();

        if (g_bodyDirty.load(std::memory_order_relaxed)) {
            const auto debounce = std::chrono::milliseconds(
                (std::max)(0, DP::Config::Get().timing.bodyDebounceMs));
            const auto now = std::chrono::steady_clock::now();
            const bool ready = g_lastBodyApply.time_since_epoch().count() == 0 ||
                               now - g_lastBodyApply >= debounce;
            if (ready && g_bodyDirty.exchange(false, std::memory_order_relaxed)) {
                DP::BodyMorphs::Apply(state.Fat(), state.Muscle());
                g_lastBodyApply = now;
                DP::Widgets::Refresh();
            }
        }

        if (g_faceDirty.exchange(false, std::memory_order_relaxed)) {
            DP::FaceMorphs::Apply(state.Fat());
        }
    }

    void requestApply()
    {
        if (g_applyQueued.exchange(true, std::memory_order_relaxed)) {
            return;
        }

        auto* tasks = SKSE::GetTaskInterface();
        if (!tasks) {
            g_applyQueued.store(false, std::memory_order_relaxed);
            return;
        }

        tasks->AddTask(&applyTask);
    }

    void onUpdate(RE::PlayerCharacter* a_player)
    {
        if (!a_player) {
            return;
        }

        // Sample every frame (not just every tick) to preserve pre-meal hunger
        // even if SunHelm subtracts it in the same frame.
        DP::Food::SampleHunger();

        if (!shouldTick()) {
            return;
        }

        auto* calendar = RE::Calendar::GetSingleton();
        if (calendar) {
            auto& state = DP::State::Get();
            const auto hadPending = state.PendingFat() > 0.0f;
            state.ApplyDecay(calendar->GetHoursPassed(), DP::Food::IsHungryOrWorse());
            if (hadPending || state.PendingFat() > 0.0f) {
                DP::Widgets::Refresh();
            }
        }

        if (!a_player->Is3DLoaded()) {
            return;
        }
        if (g_raceMenuOpen.load(std::memory_order_relaxed) &&
            DP::Config::Get().compat.obeyRaceMenuOpen) {
            return;
        }

        bool bodyWanted = g_bodyDirty.load(std::memory_order_relaxed);
        if (bodyWanted && g_lastBodyApply.time_since_epoch().count() != 0) {
            const auto debounce = std::chrono::milliseconds(
                (std::max)(0, DP::Config::Get().timing.bodyDebounceMs));
            if (std::chrono::steady_clock::now() - g_lastBodyApply < debounce) {
                bodyWanted = false;
            }
        }

        DP::NpcMorphs::Tick();

        bool wanted = bodyWanted;

        if (calendar) {
            const auto nowHours = static_cast<double>(calendar->GetHoursPassed());
            const auto faceIntervalHours = DP::Config::Get().timing.faceMinHours * 24.0f;
            if (faceIntervalHours > 0.0f && nowHours - g_lastFaceGameHours >= faceIntervalHours) {
                g_lastFaceGameHours = nowHours;
                g_faceDirty.store(true, std::memory_order_relaxed);
            }
        }

        wanted = wanted || g_faceDirty.load(std::memory_order_relaxed);
        if (wanted) {
            requestApply();
        }
    }

    void hookedUpdate(RE::PlayerCharacter* a_player, float a_delta)
    {
        if (g_originalUpdate) {
            g_originalUpdate(a_player, a_delta);
        }
        onUpdate(a_player);
    }
}

namespace DP::Tick
{
    void Install()
    {
        if (g_originalUpdate) {
            return;
        }

        // PlayerCharacter::Update is at slot 0xAD on SE/AE and 0xAF on VR.
        // Address Library resolves the vtable base address.
        const auto updateIndex = REL::Module::IsVR() ? 0xAF : 0xAD;

        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_PlayerCharacter[0] };
        const auto slot = vtable.address() + sizeof(void*) * updateIndex;
        const auto current = *reinterpret_cast<std::uintptr_t*>(slot);
        if (!isExecutableAddress(current)) {
            SKSE::log::error(
                "Tick: PlayerCharacter::Update slot 0x{:X} does not point to executable code ({:X}); hook cancelled",
                updateIndex, current);
            return;
        }

        g_originalUpdate = reinterpret_cast<UpdateFn>(vtable.write_vfunc(updateIndex, hookedUpdate));

        g_lastTick = {};
        g_lastBodyApply = {};
        g_lastFaceGameHours = -1.0;
        g_bodyDirty.store(true, std::memory_order_relaxed);
        g_faceDirty.store(true, std::memory_order_relaxed);
        DP::Food::ResetHungerSample();

        SKSE::log::info(
            "Tick: PlayerCharacter::Update hook installed (slot 0x{:X}, {})",
            updateIndex, REL::Module::IsVR() ? "VR" : "SE/AE");
    }

    void MarkBodyDirty()
    {
        g_bodyDirty.store(true, std::memory_order_relaxed);
    }

    void MarkFaceDirty()
    {
        g_faceDirty.store(true, std::memory_order_relaxed);
    }

    void SetRaceMenuOpen(bool a_open)
    {
        g_raceMenuOpen.store(a_open, std::memory_order_relaxed);
    }

    void OnLoadGame()
    {
        g_lastTick = {};
        g_lastBodyApply = {};
        g_lastFaceGameHours = -1.0;
        g_raceMenuOpen.store(false, std::memory_order_relaxed);
        g_bodyDirty.store(true, std::memory_order_relaxed);
        g_faceDirty.store(true, std::memory_order_relaxed);
        DP::Food::ResetHungerSample();
    }
}
