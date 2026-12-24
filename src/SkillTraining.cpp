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
#include <SKSE/API.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <string>

#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <Windows.h>

namespace
{
    using UseSkillFn = void (*)(RE::PlayerCharacter*, RE::ActorValue, float, RE::TESForm*, RE::SKILL_ACTION);

    // STH::Engine::Grant(enum STH::T, double, std::string_view, bool) member
    // function. On Windows x64 the string_view is passed by hidden pointer in
    // R9 and the bool is the fifth argument on the stack.
    using SkillTreeHoldGrantFn = double (*)(void*, int, double, const void*, bool);

    UseSkillFn           g_originalUseSkill{ nullptr };
    SkillTreeHoldGrantFn g_originalGrant{ nullptr };
    std::array<bool, 256> g_loggedSkillUse{};
    std::array<bool, 128> g_loggedTreeXp{};

    std::atomic<bool> g_sthHookInstalled{ false };
    std::atomic<bool> g_sthMissingLogged{ false };
    std::atomic<bool> g_sthDisabledLogged{ false };
    std::atomic<bool> g_sthFailed{ false };
    std::atomic<bool> g_treeStateWarned{ false };

    SKSE::Trampoline g_sthTrampoline{ "DynamicPhysique SkillTreeHold" };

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

    void addTraining(float a_points)
    {
        auto& state = DP::State::Get();
        state.AddTraining(a_points, gameHours(), DP::Food::IsHungryOrWorse());
        DP::Tick::MarkBodyDirty();
        DP::Widgets::Refresh();
    }

    void applySkillTreeHoldGain(int a_tree, double a_effectiveXp, int a_oldLevel, int a_newLevel)
    {
        const auto& exercise = DP::Config::Get().exercise;
        if (!exercise.useSkillTreeHoldTraining) {
            return;
        }

        float training = 0.0f;
        if (exercise.useSkillXpTraining) {
            training = DP::Exercise::PointsForSkillTreeHoldXp(a_tree, a_effectiveXp, a_oldLevel);
        } else if (a_newLevel > a_oldLevel) {
            training = DP::Exercise::PointsForSkillTreeHoldLevel(a_tree, a_newLevel, a_newLevel - a_oldLevel);
        }

        if (training <= 0.0f) {
            return;
        }

        addTraining(training);

        const auto& state = DP::State::Get();
        const auto* name = DP::Exercise::SkillTreeHoldTreeName(a_tree);
        const auto treeIndex = static_cast<std::size_t>(a_tree);
        if (treeIndex < g_loggedTreeXp.size() && !g_loggedTreeXp[treeIndex]) {
            g_loggedTreeXp[treeIndex] = true;
            SKSE::log::info(
                "SkillTraining: Skill Tree Hold '{}' xp={:.1f} level {} -> {} -> +{:.4f} training (pendingMuscle={:.4f})",
                name, a_effectiveXp, a_oldLevel, a_newLevel, training, state.PendingMuscle());
        } else {
            SKSE::log::debug(
                "Events: Skill Tree Hold '{}' xp={:.1f} level {} -> {} +{:.4f} training (pendingMuscle={:.4f})",
                name, a_effectiveXp, a_oldLevel, a_newLevel, training, state.PendingMuscle());
        }
    }

    int readSkillTreeHoldLevel(void* a_engine, int a_tree)
    {
        if (!a_engine || a_tree < 0 || a_tree >= 84) {
            return -1;
        }

        // STH::Engine stores per-tree state as 24-byte entries starting at 0x50:
        // +0x50 double progress, +0x58 int level.
        const auto* engine = static_cast<const std::uint8_t*>(a_engine);
        int level = 0;
        std::memcpy(&level,
            engine + 0x58 + 24 * static_cast<std::size_t>(a_tree),
            sizeof(level));
        if (level < 0 || level > 100000) {
            return -1;
        }
        return level;
    }

    void hookedUseSkill(
        RE::PlayerCharacter* a_self,
        RE::ActorValue       a_actorValue,
        float                a_points,
        RE::TESForm*         a_advanceObject,
        RE::SKILL_ACTION     a_advanceAction)
    {
        if (g_originalUseSkill) {
            g_originalUseSkill(a_self, a_actorValue, a_points, a_advanceObject, a_advanceAction);
        }

        if (!a_self || a_self != RE::PlayerCharacter::GetSingleton()) {
            return;
        }

        // When Skill Tree Hold compatibility is active, STH tree XP is the
        // training source so the same hit does not train muscle twice.
        if (DP::SkillTraining::IsSkillTreeHoldTrainingActive()) {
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

    double hookedSkillTreeHoldGrant(
        void*  a_engine,
        int    a_tree,
        double a_xp,
        const void* a_reason,
        bool   a_flag)
    {
        if (!g_originalGrant) {
            return 0.0;
        }

        const bool mapped = DP::Exercise::IsSkillTreeHoldTree(a_tree);
        int oldLevel = mapped ? readSkillTreeHoldLevel(a_engine, a_tree) : -1;

        const auto granted = g_originalGrant(a_engine, a_tree, a_xp, a_reason, a_flag);
        if (!mapped || granted <= 0.0) {
            return granted;
        }

        int newLevel = readSkillTreeHoldLevel(a_engine, a_tree);
        if (oldLevel < 0 || newLevel < 0) {
            if (!g_treeStateWarned.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::warn(
                    "SkillTraining: could not read Skill Tree Hold tree state for '{}'; using level fallback",
                    DP::Exercise::SkillTreeHoldTreeName(a_tree));
            }
            if (oldLevel < 0) {
                oldLevel = 0;
            }
            if (newLevel < 0) {
                newLevel = oldLevel;
            }
        }

        // Engineering note: Skill Tree Hold can award XP from task worker
        // threads, so all State/Config work is deferred to the main thread.
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([a_tree, granted, oldLevel, newLevel]() {
                applySkillTreeHoldGain(a_tree, granted, oldLevel, newLevel);
            });
        } else {
            applySkillTreeHoldGain(a_tree, granted, oldLevel, newLevel);
        }
        return granted;
    }

    bool skillTreeHoldIniEnabled()
    {
        std::ifstream file("Data/SKSE/Plugins/Skill Tree Hold.ini");
        if (!file) {
            return true;
        }

        const auto trim = [](std::string a_value) {
            const auto isSpace = [](unsigned char c) { return std::isspace(c) != 0; };
            while (!a_value.empty() && isSpace(static_cast<unsigned char>(a_value.front()))) {
                a_value.erase(a_value.begin());
            }
            while (!a_value.empty() && isSpace(static_cast<unsigned char>(a_value.back()))) {
                a_value.pop_back();
            }
            return a_value;
        };

        std::string line;
        std::string section;
        bool firstLine = true;
        while (std::getline(file, line)) {
            if (firstLine && line.size() >= 3 &&
                static_cast<unsigned char>(line[0]) == 0xEF &&
                static_cast<unsigned char>(line[1]) == 0xBB &&
                static_cast<unsigned char>(line[2]) == 0xBF) {
                line.erase(0, 3);
            }
            firstLine = false;
            line = trim(std::move(line));
            if (line.empty() || line.front() == ';' || line.front() == '#') {
                continue;
            }
            if (line.front() == '[' && line.back() == ']') {
                section = trim(line.substr(1, line.size() - 2));
                continue;
            }
            const auto equals = line.find('=');
            if (equals == std::string::npos) {
                continue;
            }
            auto key = trim(line.substr(0, equals));
            auto value = trim(line.substr(equals + 1));
            if (section == "General" && key == "bEnabled") {
                std::transform(value.begin(), value.end(), value.begin(),
                    [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
                if (value == "0" || value == "false" || value == "no" || value == "off") {
                    return false;
                }
                return true;
            }
        }
        return true;
    }

    bool findPattern(std::uintptr_t a_start, std::size_t a_size,
        const std::uint8_t* a_needle, std::size_t a_needleSize,
        std::uintptr_t& a_out)
    {
        if (!a_start || !a_needle || a_needleSize == 0 || a_size < a_needleSize) {
            return false;
        }
        const auto* start = reinterpret_cast<const std::uint8_t*>(a_start);
        const auto* end = start + (a_size - a_needleSize) + 1;
        for (const auto* it = start; it < end; ++it) {
            if (*it == a_needle[0] && std::memcmp(it, a_needle, a_needleSize) == 0) {
                a_out = reinterpret_cast<std::uintptr_t>(it);
                return true;
            }
        }
        return false;
    }

    std::uintptr_t findSkillTreeHoldGrant(HMODULE a_module)
    {
        if (!a_module) {
            return 0;
        }

        const auto base = reinterpret_cast<std::uintptr_t>(a_module);
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(base);
        if (dos->e_magic != IMAGE_DOS_SIGNATURE) {
            return 0;
        }
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS*>(base + dos->e_lfanew);
        if (nt->Signature != IMAGE_NT_SIGNATURE) {
            return 0;
        }

        // Unique byte sequence near the start of STH::Engine::Grant right
        // before it saves its arguments and reads the tree enum:
        // movaps xmm12, xmm2 ; movzx r12d, dl
        constexpr std::uint8_t kGrantMarker[] = {
            0x44, 0x0F, 0x28, 0xE2, 0x44, 0x0F, 0xB6, 0xE2
        };
        constexpr std::uint8_t kGrantPrologue[] = {
            0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57,
            0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57,
            0x48, 0x8D, 0xA8
        };

        const auto* sections = IMAGE_FIRST_SECTION(nt);
        for (WORD i = 0; i < nt->FileHeader.NumberOfSections; ++i) {
            const auto& section = sections[i];
            if ((section.Characteristics & IMAGE_SCN_MEM_EXECUTE) == 0) {
                continue;
            }
            const auto size = section.Misc.VirtualSize != 0
                                  ? static_cast<std::size_t>(section.Misc.VirtualSize)
                                  : static_cast<std::size_t>(section.SizeOfRawData);
            const auto start = base + section.VirtualAddress;
            const auto end = start + size;

            std::uintptr_t search = start;
            while (search < end) {
                std::uintptr_t marker = 0;
                if (!findPattern(search, end - search, kGrantMarker, sizeof(kGrantMarker), marker)) {
                    break;
                }
                // The function prologue is a few dozen bytes before the marker.
                if (marker >= start + sizeof(kGrantPrologue)) {
                    const auto lower = marker > start + 0x200 ? marker - 0x200 : start;
                    auto probe = marker - sizeof(kGrantPrologue);
                    for (;;) {
                        if (std::memcmp(reinterpret_cast<const void*>(probe),
                                kGrantPrologue, sizeof(kGrantPrologue)) == 0) {
                            return probe;
                        }
                        if (probe == lower) {
                            break;
                        }
                        --probe;
                    }
                }
                search = marker + 1;
            }
        }
        return 0;
    }

    void logSkillTreeHoldFailure(const char* a_reason)
    {
        if (!g_sthFailed.exchange(true, std::memory_order_acq_rel)) {
            SKSE::log::warn(
                "SkillTraining: SkillTreeHold.dll Engine::Grant hook unavailable ({}); optional Skill Tree Hold compatibility inactive",
                a_reason);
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

    void InstallSkillTreeHold()
    {
        if (g_sthHookInstalled.load(std::memory_order_acquire)) {
            return;
        }

        HMODULE module = ::GetModuleHandleW(L"SkillTreeHold.dll");
        if (!module) {
            if (!g_sthMissingLogged.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::info(
                    "SkillTraining: SkillTreeHold.dll not loaded; optional Skill Tree Hold compatibility inactive");
            }
            return;
        }

        if (!skillTreeHoldIniEnabled()) {
            if (!g_sthDisabledLogged.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::info(
                    "SkillTraining: SkillTreeHold.dll is disabled in Skill Tree Hold.ini (bEnabled=0); optional compatibility inactive");
            }
            return;
        }

        if (g_sthFailed.load(std::memory_order_acquire)) {
            return;
        }

        const auto target = findSkillTreeHoldGrant(module);
        if (!target) {
            logSkillTreeHoldFailure("signature not found");
            return;
        }

        static constexpr std::uint8_t kFirstBytes[5] = { 0x48, 0x8B, 0xC4, 0x55, 0x53 };
        if (std::memcmp(reinterpret_cast<const void*>(target), kFirstBytes, sizeof(kFirstBytes)) != 0) {
            logSkillTreeHoldFailure("unexpected function prologue");
            return;
        }

        g_sthTrampoline.create(64, reinterpret_cast<void*>(target));
        auto* stub = static_cast<std::uint8_t*>(g_sthTrampoline.allocate(32));
        if (!stub) {
            logSkillTreeHoldFailure("trampoline allocation failed");
            return;
        }

        // stub: original first 5 bytes + jmp back to target+5
        std::memcpy(stub, kFirstBytes, sizeof(kFirstBytes));
        stub[5] = 0xE9;
        const auto backDisp = static_cast<std::int64_t>(target + 5) -
                              static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(stub) + 10);
        if (backDisp < INT32_MIN || backDisp > INT32_MAX) {
            logSkillTreeHoldFailure("trampoline back-jump out of range");
            return;
        }
        const auto backDisp32 = static_cast<std::int32_t>(backDisp);
        std::memcpy(stub + 6, &backDisp32, sizeof(backDisp32));

        // absJump: absolute 64-bit jump to our hook (near trampoline keeps the
        // patch at target inside rel32 range of our DLL).
        auto* absJump = stub + 16;
        absJump[0] = 0xFF;
        absJump[1] = 0x25;
        const std::uint32_t zero = 0;
        std::memcpy(absJump + 2, &zero, sizeof(zero));
        const auto hookAddress = reinterpret_cast<std::uint64_t>(&hookedSkillTreeHoldGrant);
        std::memcpy(absJump + 8, &hookAddress, sizeof(hookAddress));

        std::uint8_t patch[5]{};
        patch[0] = 0xE9;
        const auto patchDisp = static_cast<std::int64_t>(reinterpret_cast<std::uintptr_t>(absJump)) -
                               static_cast<std::int64_t>(target + 5);
        if (patchDisp < INT32_MIN || patchDisp > INT32_MAX) {
            logSkillTreeHoldFailure("hook jump out of range");
            return;
        }
        const auto patchDisp32 = static_cast<std::int32_t>(patchDisp);
        std::memcpy(patch + 1, &patchDisp32, sizeof(patchDisp32));

        g_originalGrant = reinterpret_cast<SkillTreeHoldGrantFn>(stub);

        DWORD oldProtect{};
        if (!::VirtualProtect(reinterpret_cast<void*>(target), sizeof(patch),
                PAGE_EXECUTE_READWRITE, &oldProtect)) {
            g_originalGrant = nullptr;
            logSkillTreeHoldFailure("VirtualProtect failed");
            return;
        }
        std::memcpy(reinterpret_cast<void*>(target), patch, sizeof(patch));
        DWORD restored{};
        ::VirtualProtect(reinterpret_cast<void*>(target), sizeof(patch), oldProtect, &restored);
        ::FlushInstructionCache(::GetCurrentProcess(), reinterpret_cast<LPCVOID>(target), sizeof(patch));
        ::FlushInstructionCache(::GetCurrentProcess(), stub, 32);

        g_sthHookInstalled.store(true, std::memory_order_release);
        SKSE::log::info(
            "SkillTraining: SkillTreeHold.dll Engine::Grant hook installed at 0x{:X} (optional compatibility active)",
            target);
    }

    bool IsSkillTreeHoldLoaded() noexcept
    {
        return ::GetModuleHandleW(L"SkillTreeHold.dll") != nullptr;
    }

    bool IsSkillTreeHoldHookInstalled() noexcept
    {
        return g_sthHookInstalled.load(std::memory_order_acquire);
    }

    bool IsSkillTreeHoldTrainingActive() noexcept
    {
        return IsSkillTreeHoldHookInstalled() &&
               DP::Config::Get().exercise.useSkillTreeHoldTraining;
    }
}
