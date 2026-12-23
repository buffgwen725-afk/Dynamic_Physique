#include "NpcMorphs.h"

#include "BodyMorphs.h"
#include "Config.h"

#include <RE/A/Actor.h>
#include <RE/B/BGSKeyword.h>
#include <RE/B/BSContainer.h>
#include <RE/I/IVirtualMachine.h>
#include <RE/T/TypeTraits.h>
#include <RE/P/ProcessLists.h>
#include <RE/T/TESDataHandler.h>
#include <RE/T/TESForm.h>
#include <RE/T/TESNPC.h>
#include <RE/T/TESObjectCELL.h>
#include <RE/T/TESRace.h>
#include <SKSE/API.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <deque>
#include <random>
#include <unordered_set>
#include <utility>
#include <vector>

namespace
{
    constexpr std::size_t kRollChunk = 64;
    constexpr std::size_t kApplyChunk = 8;
    constexpr auto kScanInterval = std::chrono::seconds(1);

    DP::NpcMorphs::RollMap g_rolls;
    std::unordered_set<std::uint32_t> g_appliedActors;
    std::unordered_set<std::uint32_t> g_disabledCleared;
    std::unordered_set<std::uint32_t> g_pendingActors;
    std::deque<std::uint32_t> g_pendingQueue;

    std::vector<std::uint32_t> g_rollQueue;
    std::size_t g_rollIndex{ 0 };
    std::uint32_t g_rollGeneration{ 0 };
    bool g_rollActive{ false };
    bool g_sessionActive{ false };
    bool g_suppressApply{ false };
    bool g_scanRequested{ false };
    int g_rollAdded{ 0 };
    std::chrono::steady_clock::time_point g_lastScan{};

    std::mt19937 g_rng{ std::random_device{}() };

    float clamp01(float a_value)
    {
        return (std::clamp)(a_value, 0.0f, 1.0f);
    }

    RE::BGSKeyword* actorTypeNPC()
    {
        static RE::BGSKeyword* keyword = []() -> RE::BGSKeyword* {
            auto* data = RE::TESDataHandler::GetSingleton();
            return data ? data->LookupForm<RE::BGSKeyword>(0x00013794, "Skyrim.esm") : nullptr;
        }();
        return keyword;
    }

    DP::NpcMorphs::Roll makeRoll(const DP::NpcSettings& a_settings)
    {
        const auto fatMin = clamp01(a_settings.fatMin);
        const auto fatMax = clamp01(a_settings.fatMax);
        const auto muscleMin = clamp01(a_settings.muscleMin);
        const auto muscleMax = clamp01(a_settings.muscleMax);

        std::uniform_real_distribution<float> fatDist(
            (std::min)(fatMin, fatMax), (std::max)(fatMin, fatMax));
        std::uniform_real_distribution<float> muscleDist(
            (std::min)(muscleMin, muscleMax), (std::max)(muscleMin, muscleMax));

        return { fatDist(g_rng), muscleDist(g_rng) };
    }

    void cancelRollJob()
    {
        ++g_rollGeneration;
        g_rollActive = false;
        g_rollQueue.clear();
        g_rollIndex = 0;
    }

    void queueActor(RE::FormID a_actorID)
    {
        if (a_actorID != 0 && g_pendingActors.insert(a_actorID).second) {
            g_pendingQueue.push_back(a_actorID);
        }
    }

    void finishRollJob()
    {
        SKSE::log::info("NpcMorphs: roll complete ({} humanoid bases queued, {} newly rolled, {} total saved)",
            g_rollQueue.size(), g_rollAdded, g_rolls.size());
        g_rollActive = false;
        g_rollQueue.clear();
        g_rollIndex = 0;
    }

    bool processRollBatch(std::uint32_t a_generation)
    {
        if (a_generation != g_rollGeneration || !g_rollActive) {
            return false;
        }

        const auto& settings = DP::Config::Get().npc;
        std::size_t processed = 0;
        while (g_rollIndex < g_rollQueue.size() && processed < kRollChunk) {
            const auto baseID = g_rollQueue[g_rollIndex++];
            ++processed;
            auto* base = RE::TESForm::LookupByID<RE::TESNPC>(baseID);
            if (!base || !DP::NpcMorphs::IsHumanoidBase(base)) {
                continue;
            }
            if (g_rolls.contains(baseID)) {
                continue;
            }
            g_rolls.emplace(baseID, makeRoll(settings));
            ++g_rollAdded;
        }

        return g_rollIndex >= g_rollQueue.size();
    }

    void processRollChunk(std::uint32_t a_generation)
    {
        if (a_generation != g_rollGeneration || !g_rollActive) {
            return;
        }
        if (processRollBatch(a_generation)) {
            finishRollJob();
            return;
        }
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([a_generation]() { processRollChunk(a_generation); });
        } else {
            while (a_generation == g_rollGeneration && g_rollActive &&
                   !processRollBatch(a_generation)) {
            }
            if (a_generation == g_rollGeneration && g_rollActive) {
                finishRollJob();
            }
        }
    }

    void Native_RerollNpcs(RE::StaticFunctionTag*)
    {
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([]() { DP::NpcMorphs::RerollAll(); });
        } else {
            DP::NpcMorphs::RerollAll();
        }
    }
}

namespace DP::NpcMorphs
{
    bool IsHumanoidBase(const RE::TESNPC* a_base)
    {
        if (!a_base || a_base->IsPlayer() || a_base->IsDeleted() || a_base->IsPreset()) {
            return false;
        }
        auto* race = a_base->GetRace();
        if (!race || race->IsChildRace()) {
            return false;
        }
        auto* keyword = actorTypeNPC();
        return !keyword || race->HasKeyword(keyword);
    }

    RollMap SnapshotRolls()
    {
        return g_rolls;
    }

    void RestoreRolls(const RollMap& a_rolls)
    {
        g_rolls.clear();
        for (const auto& [baseID, roll] : a_rolls) {
            if (baseID == 0) {
                continue;
            }
            g_rolls.emplace(baseID, Roll{ clamp01(roll.fat), clamp01(roll.muscle) });
        }

        cancelRollJob();
        g_sessionActive = false;
        g_suppressApply = false;
        g_appliedActors.clear();
        g_disabledCleared.clear();
        g_pendingActors.clear();
        g_pendingQueue.clear();
        g_scanRequested = true;
        g_lastScan = {};
        BodyMorphs::ResetCache();

        SKSE::log::info("NpcMorphs: restored {} saved NPC rolls", g_rolls.size());
    }

    void Reset()
    {
        g_rolls.clear();
        cancelRollJob();
        g_sessionActive = false;
        g_suppressApply = false;
        g_appliedActors.clear();
        g_disabledCleared.clear();
        g_pendingActors.clear();
        g_pendingQueue.clear();
        g_scanRequested = true;
        g_lastScan = {};
        BodyMorphs::ResetCache();
    }

    void OnGameLoaded()
    {
        if (g_sessionActive) {
            return;
        }
        g_sessionActive = true;
        g_suppressApply = false;

        cancelRollJob();
        g_appliedActors.clear();
        g_disabledCleared.clear();
        g_pendingActors.clear();
        g_pendingQueue.clear();
        g_scanRequested = true;
        g_lastScan = {};
        BodyMorphs::ResetCache();

        if (!Config::Get().npc.enabled) {
            SKSE::log::info("NpcMorphs: disabled by config");
            return;
        }

        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            SKSE::log::warn("NpcMorphs: TESDataHandler unavailable; NPC rolls deferred");
            return;
        }

        g_rollQueue.clear();
        auto& npcs = data->GetFormArray<RE::TESNPC>();
        g_rollQueue.reserve(npcs.size());
        for (auto* base : npcs) {
            if (!base || !IsHumanoidBase(base)) {
                continue;
            }
            const auto baseID = base->GetFormID();
            if (baseID != 0 && !g_rolls.contains(baseID)) {
                g_rollQueue.push_back(baseID);
            }
        }

        g_rollIndex = 0;
        g_rollAdded = 0;
        SKSE::log::info("NpcMorphs: initial roll queued {} humanoid NPC bases ({} already saved)",
            g_rollQueue.size(), g_rolls.size());

        if (g_rollQueue.empty()) {
            return;
        }

        ++g_rollGeneration;
        g_rollActive = true;
        const auto generation = g_rollGeneration;
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask([generation]() { processRollChunk(generation); });
        } else {
            while (generation == g_rollGeneration && g_rollActive &&
                   !processRollBatch(generation)) {
            }
            if (generation == g_rollGeneration && g_rollActive) {
                finishRollJob();
            }
        }
    }

    void OnConfigReload()
    {
        if (!g_sessionActive) {
            return;
        }

        if (!Config::Get().npc.enabled) {
            cancelRollJob();
            g_suppressApply = true;
            g_appliedActors.clear();
            g_disabledCleared.clear();
            g_pendingActors.clear();
            g_pendingQueue.clear();
            g_scanRequested = true;
            return;
        }

        g_suppressApply = false;
        g_disabledCleared.clear();
        g_appliedActors.clear();
        g_pendingActors.clear();
        g_pendingQueue.clear();
        g_scanRequested = true;
        BodyMorphs::ResetCache();

        if (!g_rollActive) {
            g_sessionActive = false;
            OnGameLoaded();
        }
    }

    void RerollAll()
    {
        SKSE::log::info("NpcMorphs: reroll requested; clearing {} saved rolls", g_rolls.size());

        // Remove the old body morphs from loaded actors, then drop every old
        // roll. ReapplyToActor() also resets stale keys when actors load later.
        ClearLoadedMorphs();
        g_rolls.clear();
        g_suppressApply = false;
        g_disabledCleared.clear();
        g_sessionActive = false;
        BodyMorphs::ResetCache();

        OnGameLoaded();
        SKSE::log::info("NpcMorphs: reroll queued ({} active)", RollJobActive() ? "yes" : "no");
    }

    bool RegisterPapyrus(RE::BSScript::IVirtualMachine* a_vm)
    {
        if (!a_vm) {
            return false;
        }
        a_vm->RegisterFunction("RerollNpcs", "DPH_Native", Native_RerollNpcs);
        SKSE::log::info("NpcMorphs: registered DPH_Native.RerollNpcs");
        return true;
    }

    bool TryApplyToActor(RE::Actor* a_actor)
    {
        if (!a_actor || a_actor->IsPlayerRef() || !a_actor->Is3DLoaded()) {
            return false;
        }

        const auto& settings = Config::Get().npc;
        if (!g_sessionActive || g_suppressApply || !settings.enabled) {
            return false;
        }

        auto* base = a_actor->GetActorBase();
        if (!IsHumanoidBase(base)) {
            return false;
        }

        const auto baseID = base->GetFormID();
        auto it = g_rolls.find(baseID);
        if (it == g_rolls.end()) {
            it = g_rolls.emplace(baseID, makeRoll(settings)).first;
            SKSE::log::debug("NpcMorphs: rolled base {:08X} on demand (fat={:.3f}, muscle={:.3f})",
                baseID, it->second.fat, it->second.muscle);
        }

        auto& roll = it->second;
        BodyMorphs::ApplyToActor(a_actor, roll.fat, roll.muscle, true);

        g_appliedActors.insert(a_actor->GetFormID());
        return true;
    }

    void Tick()
    {
        if (!g_sessionActive) {
            return;
        }

        if (!Config::Get().npc.enabled) {
            const auto now = std::chrono::steady_clock::now();
            if (!g_scanRequested && g_lastScan.time_since_epoch().count() != 0 &&
                now - g_lastScan < kScanInterval) {
                return;
            }
            g_lastScan = now;
            g_scanRequested = false;

            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                lists->ForAllActors([](RE::Actor* a_actor) {
                    if (!a_actor || a_actor->IsPlayerRef() || !a_actor->Is3DLoaded() ||
                        g_disabledCleared.contains(a_actor->GetFormID())) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    auto* base = a_actor->GetActorBase();
                    if (!IsHumanoidBase(base)) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    g_disabledCleared.insert(a_actor->GetFormID());
                    BodyMorphs::ClearActor(a_actor);
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            return;
        }

        if (g_suppressApply) {
            return;
        }

        std::size_t processed = 0;
        while (processed < kApplyChunk && !g_pendingQueue.empty()) {
            const auto actorID = g_pendingQueue.front();
            g_pendingQueue.pop_front();
            if (!g_pendingActors.erase(actorID)) {
                continue;
            }
            ++processed;
            if (auto* actor = RE::TESForm::LookupByID<RE::Actor>(actorID)) {
                (void)TryApplyToActor(actor);
            }
        }

        const auto now = std::chrono::steady_clock::now();
        if (!g_scanRequested && g_lastScan.time_since_epoch().count() != 0 &&
            now - g_lastScan < kScanInterval) {
            return;
        }
        g_lastScan = now;
        g_scanRequested = false;

        if (auto* lists = RE::ProcessLists::GetSingleton()) {
            lists->ForAllActors([&processed](RE::Actor* a_actor) {
                if (!a_actor || a_actor->IsPlayerRef() ||
                    g_appliedActors.contains(a_actor->GetFormID()) ||
                    !a_actor->Is3DLoaded()) {
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                if (processed >= kApplyChunk) {
                    queueActor(a_actor->GetFormID());
                    return RE::BSContainer::ForEachResult::kContinue;
                }
                ++processed;
                (void)TryApplyToActor(a_actor);
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
    }

    void OnActorAttached(RE::Actor* a_actor)
    {
        if (!a_actor || a_actor->IsPlayerRef()) {
            return;
        }
        g_appliedActors.erase(a_actor->GetFormID());
        g_disabledCleared.erase(a_actor->GetFormID());
        BodyMorphs::ResetActorCache(a_actor);
        if (Config::Get().npc.enabled) {
            queueActor(a_actor->GetFormID());
        }
        g_scanRequested = true;
    }

    void OnActorDetached(RE::Actor* a_actor)
    {
        if (!a_actor || a_actor->IsPlayerRef()) {
            return;
        }
        g_appliedActors.erase(a_actor->GetFormID());
        g_disabledCleared.erase(a_actor->GetFormID());
        g_pendingActors.erase(a_actor->GetFormID());
        BodyMorphs::ResetActorCache(a_actor);
    }

    void OnCellLoaded(RE::TESObjectCELL* a_cell)
    {
        if (!a_cell) {
            return;
        }

        if (!Config::Get().npc.enabled) {
            a_cell->ForEachReference([](RE::TESObjectREFR* a_ref) {
                auto* actor = a_ref ? a_ref->As<RE::Actor>() : nullptr;
                if (actor && !actor->IsPlayerRef()) {
                    g_disabledCleared.erase(actor->GetFormID());
                    BodyMorphs::ResetActorCache(actor);
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
            g_scanRequested = true;
            return;
        }

        a_cell->ForEachReference([](RE::TESObjectREFR* a_ref) {
            auto* actor = a_ref ? a_ref->As<RE::Actor>() : nullptr;
            if (actor && !actor->IsPlayerRef()) {
                g_appliedActors.erase(actor->GetFormID());
                BodyMorphs::ResetActorCache(actor);
                queueActor(actor->GetFormID());
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
        g_scanRequested = true;
    }

    void OnObodyApply(RE::TESForm* a_sender)
    {
        if (!Config::Get().npc.enabled) {
            return;
        }
        if (auto* actor = a_sender ? a_sender->As<RE::Actor>() : nullptr) {
            if (!actor->IsPlayerRef()) {
                g_appliedActors.erase(actor->GetFormID());
                BodyMorphs::ResetActorCache(actor);
                queueActor(actor->GetFormID());
                g_scanRequested = true;
                return;
            }
        }
        g_appliedActors.clear();
        g_scanRequested = true;
    }

    void ClearLoadedMorphs()
    {
        g_suppressApply = true;
        if (auto* lists = RE::ProcessLists::GetSingleton()) {
            lists->ForAllActors([](RE::Actor* a_actor) {
                if (a_actor && !a_actor->IsPlayerRef() && a_actor->Is3DLoaded()) {
                    auto* base = a_actor->GetActorBase();
                    if (IsHumanoidBase(base)) {
                        BodyMorphs::ClearActor(a_actor);
                    }
                }
                return RE::BSContainer::ForEachResult::kContinue;
            });
        }
        g_appliedActors.clear();
        g_disabledCleared.clear();
        g_pendingActors.clear();
        g_pendingQueue.clear();
    }

    bool FindRoll(std::uint32_t a_baseID, Roll& a_out)
    {
        const auto it = g_rolls.find(a_baseID);
        if (it == g_rolls.end()) {
            return false;
        }
        a_out = it->second;
        return true;
    }

    std::size_t RollCount()
    {
        return g_rolls.size();
    }

    std::size_t AppliedActorCount()
    {
        return g_appliedActors.size();
    }

    bool IsActorApplied(std::uint32_t a_actorID)
    {
        return g_appliedActors.contains(a_actorID);
    }

    bool RollJobActive()
    {
        return g_rollActive;
    }
}
