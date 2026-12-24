#include "Events.h"

#include "BodyMorphs.h"
#include "Config.h"
#include "Exercise.h"
#include "FaceMorphs.h"
#include "Food.h"
#include "McmStats.h"
#include "NpcMorphs.h"
#include "PluginUtils.h"
#include "RaceMenu.h"
#include "SkillTraining.h"
#include "State.h"
#include "Tick.h"
#include "Widgets.h"

#include <RE/A/Actor.h>
#include <RE/C/Calendar.h>
#include <RE/M/MenuOpenCloseEvent.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/S/SkillIncrease.h>
#include <RE/S/ScriptEventSourceHolder.h>
#include <RE/T/TESCellAttachDetachEvent.h>
#include <RE/T/TESCellFullyLoadedEvent.h>
#include <RE/T/TESDataHandler.h>
#include <RE/T/TESEquipEvent.h>
#include <RE/T/TESForm.h>
#include <RE/T/TESLoadGameEvent.h>
#include <RE/T/TESNPC.h>
#include <RE/T/TESSleepStopEvent.h>
#include <RE/T/TESWaitStopEvent.h>
#include <RE/U/UI.h>
#include <SKSE/API.h>
#include <SKSE/Events.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string_view>

namespace
{
    bool g_registered{ false };
    bool g_holderRegistered{ false };
    bool g_skillRegistered{ false };
    bool g_menuRegistered{ false };
    bool g_modEventRegistered{ false };

    RE::FormID g_lastFoodID{ 0 };
    std::chrono::steady_clock::time_point g_lastFoodTime{};

    float g_weightBeforeSleep{ -1.0f };
    bool g_sleepMenuSeen{ false };
    std::chrono::steady_clock::time_point g_sleepMenuTime{};

    void resetSleepCapture()
    {
        g_weightBeforeSleep = -1.0f;
        g_sleepMenuSeen = false;
    }

    double gameHours()
    {
        auto* calendar = RE::Calendar::GetSingleton();
        return calendar ? static_cast<double>(calendar->GetHoursPassed()) : 0.0;
    }

    bool isDuplicateFood(RE::FormID a_formID)
    {
        const auto now = std::chrono::steady_clock::now();
        if (a_formID == g_lastFoodID && now - g_lastFoodTime < std::chrono::milliseconds(750)) {
            return true;
        }
        g_lastFoodID = a_formID;
        g_lastFoodTime = now;
        return false;
    }

    void refreshBaseline()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        if (!actorBase) {
            return;
        }

        auto& state = DP::State::Get();
        const auto previous = state.BaselineWeight();
        state.SetBaselineWeight(actorBase->weight);
        if (std::abs(previous - actorBase->weight) > 0.01f) {
            SKSE::log::info("Events: Baseline Weight updated ({:.2f} -> {:.2f})",
                previous, actorBase->weight);
        }
    }

    void ensureBaseline()
    {
        if (DP::State::Get().Initialized()) {
            return;
        }

        refreshBaseline();
    }

    bool isConfigMenu(std::string_view a_menu)
    {
        return a_menu == "Mod Configuration Menu" ||
               a_menu == "Mod Configuration" ||
               a_menu == "Mod configuration" ||
               a_menu == "UIHOLD Mod Settings" ||
               a_menu == "UIHOLD Mod settings" ||
               a_menu == "Mod Settings" ||
               a_menu == "Journal Menu" ||
               a_menu == "CustomMenu" ||
               a_menu.find("Config") != std::string_view::npos ||
               a_menu.find("MCM") != std::string_view::npos ||
               a_menu.find("UIHOLD") != std::string_view::npos;
    }

    bool pumpingIronLoaded()
    {
        const auto& plugin = DP::Config::Get().compat.pumpingIronPlugin;
        if (plugin.empty()) {
            return false;
        }
        return DP::IsPluginLoaded(plugin);
    }

    void restoreWeightIfNeeded()
    {
        auto& state = DP::State::Get();
        const auto& compat = DP::Config::Get().compat;

        auto target = state.BaselineWeight();
        const auto now = std::chrono::steady_clock::now();
        if (g_sleepMenuSeen && g_weightBeforeSleep > 0.0f &&
            now - g_sleepMenuTime < std::chrono::minutes(30)) {
            // Weight captured when the sleep menu opened: this is the value
            // before Pumping Iron changed it.
            target = g_weightBeforeSleep;
        }

        if (!compat.restoreWeightAfterSleep || !pumpingIronLoaded() ||
            !state.Initialized() || target <= 0.0f) {
            resetSleepCapture();
            return;
        }

        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        if (!actorBase) {
            resetSleepCapture();
            return;
        }

        if (std::abs(actorBase->weight - target) <= 0.01f) {
            state.SetBaselineWeight(target);
            resetSleepCapture();
            return;
        }

        const auto previous = actorBase->weight;
        actorBase->weight = target;
        state.SetBaselineWeight(target);
        DP::BodyMorphs::ResetCache();
        DP::FaceMorphs::QueueNiNodeUpdate();
        DP::Tick::MarkBodyDirty();
        resetSleepCapture();

        SKSE::log::info(
            "Events: Pumping Iron changed Weight {:.2f} -> {:.2f}; restored to {:.2f}",
            previous, target, target);
    }

    class EquipSink final : public RE::BSTEventSink<RE::TESEquipEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESEquipEvent* a_event,
            RE::BSTEventSource<RE::TESEquipEvent>*) override
        {
            if (!a_event || !a_event->equipped || !a_event->actor ||
                !a_event->actor->IsPlayerRef()) {
                return RE::BSEventNotifyControl::kContinue;
            }

            auto* form = RE::TESForm::LookupByID(a_event->baseObject);
            if (!DP::Food::IsFood(form) || isDuplicateFood(a_event->baseObject)) {
                return RE::BSEventNotifyControl::kContinue;
            }

            const char* editorID = form->GetFormEditorID();
            const char* label = editorID && *editorID ? editorID : "<no EditorID>";
            const auto points = DP::Food::PointsFor(form);
            if (points <= 0.0f) {
                SKSE::log::info(
                    "Events: food '{}' ({:08X}) gave 0 points; no fat added",
                    label, a_event->baseObject);
                return RE::BSEventNotifyControl::kContinue;
            }

            auto& state = DP::State::Get();
            const auto excess = DP::Food::ExcessPointsFor(points);
            const bool hungry = DP::Food::IsHungryOrWorse();
            state.AddFood(points, excess, gameHours(), hungry);
            DP::Tick::MarkBodyDirty();
            DP::Widgets::Refresh();

            char hungerBuffer[32]{};
            float hunger = 0.0f;
            if (DP::Food::TryGetHunger(hunger)) {
                std::snprintf(hungerBuffer, sizeof(hungerBuffer), "%.1f", hunger);
            } else {
                std::snprintf(hungerBuffer, sizeof(hungerBuffer), "n/a");
            }
            SKSE::log::info(
                "Events: food '{}' ({:08X}) +{:.1f} points (+{:.1f} excess, hunger={}, hungry={}) pendingFat={:.4f} fat={:.3f} muscle={:.3f}",
                label, a_event->baseObject, points, excess, hungerBuffer,
                hungry ? "yes" : "no", state.PendingFat(), state.Fat(), state.Muscle());

            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class SkillSink final : public RE::BSTEventSink<RE::SkillIncrease::Event>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::SkillIncrease::Event* a_event,
            RE::BSTEventSource<RE::SkillIncrease::Event>*) override
        {
            if (!a_event || !a_event->player ||
                a_event->player != RE::PlayerCharacter::GetSingleton()) {
                return RE::BSEventNotifyControl::kContinue;
            }
            if (DP::Config::Get().exercise.useSkillXpTraining ||
                DP::SkillTraining::IsSkillTreeHoldTrainingActive()) {
                return RE::BSEventNotifyControl::kContinue;
            }

            const auto points = DP::Exercise::PointsFor(a_event->actorValue);
            if (points <= 0.0f) {
                return RE::BSEventNotifyControl::kContinue;
            }

            auto& state = DP::State::Get();
            state.AddTraining(points, gameHours(), DP::Food::IsHungryOrWorse());
            DP::Tick::MarkBodyDirty();
            DP::Widgets::Refresh();

            SKSE::log::debug("Events: training +{:.2f} points (fat={:.3f}, muscle={:.3f})",
                points, state.Fat(), state.Muscle());

            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class SleepSink final : public RE::BSTEventSink<RE::TESSleepStopEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESSleepStopEvent* a_event,
            RE::BSTEventSource<RE::TESSleepStopEvent>*) override
        {
            (void)a_event;
            DP::State::Get().ApplySleep(gameHours(), DP::Food::IsHungryOrWorse());
            restoreWeightIfNeeded();
            DP::BodyMorphs::ResetCache();
            DP::Tick::MarkBodyDirty();
            DP::Tick::MarkFaceDirty();
            DP::Widgets::Refresh();
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class WaitSink final : public RE::BSTEventSink<RE::TESWaitStopEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESWaitStopEvent*,
            RE::BSTEventSource<RE::TESWaitStopEvent>*) override
        {
            resetSleepCapture();
            DP::State::Get().ApplyDecay(gameHours(), DP::Food::IsHungryOrWorse());
            DP::BodyMorphs::ResetCache();
            DP::Tick::MarkBodyDirty();
            DP::Tick::MarkFaceDirty();
            DP::Widgets::Refresh();
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class ModEventSink final : public RE::BSTEventSink<SKSE::ModCallbackEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const SKSE::ModCallbackEvent* a_event,
            RE::BSTEventSource<SKSE::ModCallbackEvent>*) override
        {
            if (a_event && a_event->eventName == "Obody_ApplyMorph") {
                // OBody just reapplied its preset; rewrite our keys in case
                // its cleanup affected the cache.
                DP::BodyMorphs::ResetCache();
                DP::NpcMorphs::OnObodyApply(a_event->sender);
                DP::Tick::MarkBodyDirty();
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class LoadSink final : public RE::BSTEventSink<RE::TESLoadGameEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESLoadGameEvent*,
            RE::BSTEventSource<RE::TESLoadGameEvent>*) override
        {
            resetSleepCapture();
            ensureBaseline();
            DP::RaceMenu::RequestInterfaces();
            DP::BodyMorphs::ResetCache();
            DP::FaceMorphs::ResetCache();
            DP::Tick::OnLoadGame();
            DP::NpcMorphs::OnGameLoaded();
            DP::Widgets::Register();
            DP::Widgets::OnLoadGame();
            DP::McmStats::ResetCache();
            DP::McmStats::RequestUpdate(false);
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class MenuSink final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::MenuOpenCloseEvent* a_event,
            RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
        {
            if (!a_event) {
                return RE::BSEventNotifyControl::kContinue;
            }

            const std::string_view menuName{ a_event->menuName.c_str() };
            if (menuName != "HUD Menu") {
                DP::Widgets::Refresh();
            }

            if (a_event->opening && isConfigMenu(menuName)) {
                DP::Config::ResolveProvider();
                DP::McmStats::RequestUpdate(true);
            }

            if (a_event->opening && a_event->menuName == "Sleep/Wait Menu") {
                auto* player = RE::PlayerCharacter::GetSingleton();
                auto* actorBase = player ? player->GetActorBase() : nullptr;
                if (actorBase) {
                    g_weightBeforeSleep = actorBase->weight;
                    g_sleepMenuTime = std::chrono::steady_clock::now();
                    g_sleepMenuSeen = true;
                }
            }

            if (a_event->menuName == "RaceSex Menu") {
                DP::Tick::SetRaceMenuOpen(a_event->opening);
                if (!a_event->opening) {
                    // If the player changed Weight in RaceMenu, that is the
                    // legitimate baseline; the Pumping Iron guard must not
                    // revert it on the next sleep.
                    refreshBaseline();
                    DP::BodyMorphs::ResetCache();
                    DP::Tick::MarkBodyDirty();
                    DP::Tick::MarkFaceDirty();
                }
            }

            if (!a_event->opening) {
                if (isConfigMenu(menuName)) {
                    DP::Config::ReloadMCM();
                    DP::NpcMorphs::OnConfigReload();
                    DP::Tick::MarkBodyDirty();
                    DP::Tick::MarkFaceDirty();
                    DP::Widgets::OnConfigChanged();
                    DP::McmStats::ResetCache();
                    DP::McmStats::RequestUpdate(false);
                }
            }

            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class CellAttachSink final : public RE::BSTEventSink<RE::TESCellAttachDetachEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESCellAttachDetachEvent* a_event,
            RE::BSTEventSource<RE::TESCellAttachDetachEvent>*) override
        {
            if (a_event && a_event->reference) {
                if (auto* actor = a_event->reference->As<RE::Actor>()) {
                    if (a_event->attached) {
                        DP::NpcMorphs::OnActorAttached(actor);
                    } else {
                        DP::NpcMorphs::OnActorDetached(actor);
                    }
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    class CellLoadSink final : public RE::BSTEventSink<RE::TESCellFullyLoadedEvent>
    {
    public:
        RE::BSEventNotifyControl ProcessEvent(
            const RE::TESCellFullyLoadedEvent* a_event,
            RE::BSTEventSource<RE::TESCellFullyLoadedEvent>*) override
        {
            if (a_event && a_event->cell) {
                auto* player = RE::PlayerCharacter::GetSingleton();
                if (player && player->GetParentCell() == a_event->cell) {
                    DP::NpcMorphs::OnCellLoaded(a_event->cell);
                }
            }
            return RE::BSEventNotifyControl::kContinue;
        }
    };

    EquipSink g_equipSink;
    SkillSink g_skillSink;
    SleepSink g_sleepSink;
    WaitSink g_waitSink;
    LoadSink g_loadSink;
    MenuSink g_menuSink;
    ModEventSink g_modEventSink;
    CellAttachSink g_cellAttachSink;
    CellLoadSink g_cellLoadSink;
}

namespace DP::Events
{
    void EnsureBaseline()
    {
        ensureBaseline();
    }

    void RefreshBaseline()
    {
        refreshBaseline();
    }

    bool Register()
    {
        if (g_registered) {
            return true;
        }

        auto* holder = RE::ScriptEventSourceHolder::GetSingleton();
        if (!holder) {
            SKSE::log::warn("Events: ScriptEventSourceHolder unavailable");
            return false;
        }

        if (!g_holderRegistered) {
            holder->AddEventSink<RE::TESEquipEvent>(&g_equipSink);
            holder->AddEventSink<RE::TESSleepStopEvent>(&g_sleepSink);
            holder->AddEventSink<RE::TESWaitStopEvent>(&g_waitSink);
            holder->AddEventSink<RE::TESLoadGameEvent>(&g_loadSink);
            holder->AddEventSink<RE::TESCellAttachDetachEvent>(&g_cellAttachSink);
            holder->AddEventSink<RE::TESCellFullyLoadedEvent>(&g_cellLoadSink);
            g_holderRegistered = true;
        }

        if (!g_skillRegistered) {
            if (auto* skillSource = RE::SkillIncrease::GetEventSource()) {
                skillSource->AddEventSink(&g_skillSink);
                g_skillRegistered = true;
            } else {
                SKSE::log::warn("Events: SkillIncrease event source unavailable (will retry)");
            }
        }

        if (!g_menuRegistered) {
            if (auto* ui = RE::UI::GetSingleton()) {
                ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_menuSink);
                g_menuRegistered = true;
            }
        }

        if (!g_modEventRegistered) {
            if (auto* modEvents = SKSE::GetModCallbackEventSource()) {
                modEvents->AddEventSink(&g_modEventSink);
                g_modEventRegistered = true;
            }
        }

        ensureBaseline();
        g_registered = g_holderRegistered && g_skillRegistered && g_menuRegistered && g_modEventRegistered;
        if (g_registered) {
            SKSE::log::info("Events: sinks registered");
        }
        return g_registered;
    }
}
