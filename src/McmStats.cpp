#include "McmStats.h"

#include "Config.h"
#include "Food.h"
#include "PluginUtils.h"
#include "RaceMenu.h"
#include "SkillTraining.h"
#include "State.h"
#include "Widgets.h"

#include <RE/B/BSFixedString.h>
#include <RE/B/BSTSmartPointer.h>
#include <RE/C/Calendar.h>
#include <RE/F/FormTypes.h>
#include <RE/F/FunctionArguments.h>
#include <RE/I/IStackCallbackFunctor.h>
#include <RE/I/IObjectHandlePolicy.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/T/TESDataHandler.h>
#include <RE/T/TESForm.h>
#include <RE/T/TESNPC.h>
#include <RE/T/TESQuest.h>
#include <RE/V/VirtualMachine.h>
#include <SKSE/API.h>
#include <SKSE/Logger.h>

#include <array>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#ifndef NOMINMAX
#    define NOMINMAX
#endif
#include <Windows.h>

namespace
{
    struct StatLine
    {
        const char* id;
        std::string value;
    };

    std::vector<std::string>   g_lastValues;
    bool                       g_hasPushed{ false };
    std::atomic<bool>          g_updateQueued{ false };
    std::atomic<bool>          g_refreshMenu{ false };
    bool                       g_dispatchFailedLogged{ false };
    bool                       g_updatedLogged{ false };

    const char* fatStage(float a_score)
    {
        if (a_score < 0.15f) return "Lean";
        if (a_score < 0.35f) return "Soft";
        if (a_score < 0.60f) return "Chubby";
        if (a_score < 0.85f) return "Heavy";
        return "Very heavy";
    }

    const char* muscleStage(float a_score)
    {
        if (a_score < 0.10f) return "Untrained";
        if (a_score < 0.30f) return "Toned";
        if (a_score < 0.55f) return "Fit";
        if (a_score < 0.80f) return "Athletic";
        return "Very muscular";
    }

    std::string formatPercent(float a_value)
    {
        char buffer[32]{};
        std::snprintf(buffer, sizeof(buffer), "%.1f%%", static_cast<double>(a_value) * 100.0);
        return buffer;
    }

    std::string formatScoreWithStage(float a_value, const char* a_stage)
    {
        char buffer[64]{};
        std::snprintf(buffer, sizeof(buffer), "%.1f%% (%s)",
            static_cast<double>(a_value) * 100.0, a_stage);
        return buffer;
    }

    std::string buildHungerValue()
    {
        float hunger = 0.0f;
        if (!DP::Food::TryGetHunger(hunger)) {
            return "n/a";
        }

        int level = 0;
        if (DP::Food::TryGetHungerLevel(level)) {
            static constexpr std::array<const char*, 6> kLevels{
                "Well Fed", "Satisfied", "Hungry", "Very Hungry", "Ravenous", "Starving"
            };
            const char* label = (level >= 0 && level < static_cast<int>(kLevels.size()))
                                    ? kLevels[static_cast<std::size_t>(level)]
                                    : "Unknown";
            char buffer[64]{};
            std::snprintf(buffer, sizeof(buffer), "%.0f (%s)",
                static_cast<double>(hunger), label);
            return buffer;
        }

        char buffer[32]{};
        std::snprintf(buffer, sizeof(buffer), "%.0f", static_cast<double>(hunger));
        return buffer;
    }

    std::string buildTrainingValue()
    {
        const auto& state = DP::State::Get();
        double hours = 0.0;
        if (auto* calendar = RE::Calendar::GetSingleton()) {
            hours = static_cast<double>(calendar->GetHoursPassed());
        }
        const auto day = static_cast<int>(hours / 24.0);
        const auto used = day == state.DailyTrainingDay() ? state.DailyTrainingPoints() : 0.0f;
        const auto cap = DP::Config::Get().state.dailyTrainingCap;
        char buffer[64]{};
        std::snprintf(buffer, sizeof(buffer), "%.1f / %.0f",
            static_cast<double>(used), static_cast<double>(cap));
        return buffer;
    }

    std::string buildWeightValue()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        if (!actorBase) {
            return "n/a";
        }
        char buffer[64]{};
        std::snprintf(buffer, sizeof(buffer), "%.1f / %.1f",
            static_cast<double>(DP::State::Get().BaselineWeight()),
            static_cast<double>(actorBase->weight));
        return buffer;
    }

    bool pluginLoaded(std::string_view a_name)
    {
        return DP::IsPluginLoaded(a_name);
    }

    bool moduleLoaded(const wchar_t* a_name)
    {
        return ::GetModuleHandleW(a_name) != nullptr;
    }

    std::vector<StatLine> buildStatLines()
    {
        const auto& state = DP::State::Get();
        const auto& config = DP::Config::Get();

        std::string pendingFat = formatPercent(state.EstimatedPendingFatGain());
        if (state.PendingFat() > 0.00001f && state.PendingFatHoursLeft() > 0.05f) {
            char suffix[32]{};
            std::snprintf(suffix, sizeof(suffix), " (~%.1f h)",
                static_cast<double>(state.PendingFatHoursLeft()));
            pendingFat += suffix;
        }

        const bool lastSeedLoaded = DP::Food::IsLastSeedLoaded();
        const bool lastSeedActive = lastSeedLoaded && DP::Food::IsLastSeedActive();
        const bool sunHelmLoaded = DP::Food::IsSunHelmLoaded();
        const bool sunHelmActive = sunHelmLoaded && DP::Food::IsSunHelmActive();
        const bool bodyMorph = DP::RaceMenu::BodyMorph() != nullptr;
        const bool faceMorph = DP::RaceMenu::FaceMorph() != nullptr;
        const bool raceMenuLoaded = moduleLoaded(L"skee64.dll");
        const bool uiHold = moduleLoaded(L"UIHOLD.dll") ||
                            pluginLoaded("UIHOLD - Mod settings.esp");
        const bool skyUi = pluginLoaded("SkyUI_SE.esp");
        const bool mcmHelper = moduleLoaded(L"MCMHelper.dll") ||
                               pluginLoaded("MCMHelper.esp");
        const bool magelightAvailable = DP::Widgets::IsAvailable();
        const bool magelightLoaded = moduleLoaded(L"Magelight.dll");
        const bool pumpingIronLoaded =
            !config.compat.pumpingIronPlugin.empty() &&
            pluginLoaded(config.compat.pumpingIronPlugin);
        const bool isLastSeedProvider =
            config.food.provider == DP::FoodProvider::kLastSeed;
        const char* providerLabel = isLastSeedProvider ? "Last Seed" : "SunHelm";
        const bool providerLoaded = isLastSeedProvider ? lastSeedLoaded : sunHelmLoaded;
        const bool providerActive = isLastSeedProvider ? lastSeedActive : sunHelmActive;

        std::vector<std::string> warnings;

        std::string raceMenuStatus;
        if (bodyMorph) {
            raceMenuStatus = "OK (BodyMorph)";
        } else if (raceMenuLoaded) {
            raceMenuStatus = "BodyMorph unavailable";
            warnings.emplace_back("RaceMenu/BodyMorph unavailable");
        } else {
            raceMenuStatus = "MISSING (RaceMenu)";
            warnings.emplace_back("RaceMenu missing");
        }

        const std::string faceMorphStatus =
            faceMorph ? "OK" : "Not available (optional)";
        const std::string lastSeedStatus =
            !lastSeedLoaded ? "Not installed" :
            (lastSeedActive ? "OK (active)" : "Detected (inactive)");
        const std::string sunHelmStatus =
            !sunHelmLoaded ? "Not installed" :
            (sunHelmActive ? "OK (active)" : "Detected (inactive)");

        std::string providerStatus;
        if (!lastSeedLoaded && !sunHelmLoaded) {
            providerStatus = "MISSING (Last Seed/SunHelm)";
            warnings.emplace_back("Last Seed/SunHelm missing");
        } else if (!providerLoaded) {
            providerStatus = "MISSING (provider plugin)";
            warnings.emplace_back("food provider plugin missing");
        } else if (!providerActive) {
            providerStatus = std::string(providerLabel) + " inactive";
            warnings.emplace_back(std::string(providerLabel) + " hunger inactive");
        } else {
            providerStatus = std::string("OK (") + providerLabel + ")";
        }

        std::string uiStatus;
        if (uiHold) {
            uiStatus = "OK (UIHOLD)";
        } else if (skyUi && mcmHelper) {
            uiStatus = "OK (SkyUI + MCM Helper)";
        } else if (skyUi) {
            uiStatus = "MCM Helper missing";
            warnings.emplace_back("MCM Helper missing");
        } else if (mcmHelper) {
            uiStatus = "SkyUI missing";
            warnings.emplace_back("SkyUI missing");
        } else {
            uiStatus = "MCM open";
        }

        const std::string magelightStatus =
            magelightAvailable ? "OK" :
            (magelightLoaded ? "Loaded; HUD view unavailable"
                             : "Not installed (optional)");
        const std::string oBodyStatus =
            pluginLoaded("OBody.esp") ? "Detected (optional)" : "Not installed (optional)";
        const std::string pumpingIronStatus =
            config.compat.pumpingIronPlugin.empty() ? "Disabled in config" :
            (pumpingIronLoaded ? "Detected (optional)" : "Not installed (optional)");
        const std::string skillTreeHoldStatus =
            !DP::SkillTraining::IsSkillTreeHoldLoaded() ? "Not installed (optional)" :
            (!DP::SkillTraining::IsSkillTreeHoldHookInstalled() ? "Loaded (hook unavailable)" :
                (config.exercise.useSkillTreeHoldTraining
                    ? "Detected (optional, active)"
                    : "Detected (disabled in settings)"));

        std::string summary;
        if (warnings.empty()) {
            summary = "OK (required dependencies present)";
        } else {
            summary = "WARNING: ";
            for (std::size_t i = 0; i < warnings.size(); ++i) {
                if (i > 0) {
                    summary += "; ";
                }
                summary += warnings[i];
            }
        }

        return std::vector<StatLine>{
            { "sDepSummary:Compat", std::move(summary) },
            { "sStatsFat:Stats", formatScoreWithStage(state.Fat(), fatStage(state.Fat())) },
            { "sStatsMuscle:Stats", formatScoreWithStage(state.Muscle(), muscleStage(state.Muscle())) },
            { "sStatsPendingFat:Stats", std::move(pendingFat) },
            { "sStatsPendingMuscle:Stats", formatPercent(state.EstimatedPendingMuscleGain()) },
            { "sStatsTraining:Stats", buildTrainingValue() },
            { "sStatsHunger:Stats", buildHungerValue() },
            { "sStatsWeight:Stats", buildWeightValue() },
            { "sStatsProvider:Stats", providerLabel },
            { "sDepDLL:Compat", "Loaded (DLL active)" },
            { "sDepRaceMenu:Compat", std::move(raceMenuStatus) },
            { "sDepFaceMorph:Compat", faceMorphStatus },
            { "sDepLastSeed:Compat", lastSeedStatus },
            { "sDepSunHelm:Compat", sunHelmStatus },
            { "sDepProvider:Compat", std::move(providerStatus) },
            { "sDepUI:Compat", std::move(uiStatus) },
            { "sDepMagelight:Compat", magelightStatus },
            { "sDepOBody:Compat", oBodyStatus },
            { "sDepPumpingIron:Compat", pumpingIronStatus },
            { "sDepSkillTreeHold:Compat", skillTreeHoldStatus }
        };
    }

    bool dispatchVoidMethod(
        RE::BSScript::IVirtualMachine* a_machine,
        RE::VMHandle                   a_handle,
        const char*                    a_function)
    {
        auto* args = RE::MakeFunctionArguments();
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        return a_machine->DispatchMethodCall2(
            a_handle,
            RE::BSFixedString{ "MCM_ConfigBase" },
            RE::BSFixedString{ a_function },
            args,
            callback);
    }

    void updateNow(bool a_refreshMenu)
    {
        auto* quest = RE::TESForm::LookupByEditorID<RE::TESQuest>("DFM_MCMQuest");
        if (!quest) {
            return;
        }

        auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!machine) {
            return;
        }
        auto* policy = machine->GetObjectHandlePolicy();
        if (!policy) {
            return;
        }
        const auto handle = policy->GetHandleForObject(RE::FormType::Quest, quest);
        if (handle == policy->EmptyHandle()) {
            return;
        }

        const auto lines = buildStatLines();
        if (g_lastValues.size() != lines.size()) {
            g_lastValues.resize(lines.size());
        }
        bool changed = false;
        for (std::size_t i = 0; i < lines.size(); ++i) {
            if (g_hasPushed && g_lastValues[i] == lines[i].value) {
                continue;
            }

            auto* args = RE::MakeFunctionArguments(
                RE::BSFixedString{ lines[i].id },
                RE::BSFixedString{ lines[i].value.c_str() });
            RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
            const bool ok = machine->DispatchMethodCall2(
                handle,
                RE::BSFixedString{ "MCM_ConfigBase" },
                RE::BSFixedString{ "SetModSettingString" },
                args,
                callback);
            if (!ok) {
                if (!g_dispatchFailedLogged) {
                    g_dispatchFailedLogged = true;
                    SKSE::log::debug(
                        "McmStats: could not call MCM_ConfigBase.SetModSettingString");
                }
                return;
            }
            g_lastValues[i] = lines[i].value;
            changed = true;
        }
        g_hasPushed = true;

        if (changed && a_refreshMenu) {
            (void)dispatchVoidMethod(machine, handle, "RefreshMenu");
            if (!g_updatedLogged) {
                g_updatedLogged = true;
                SKSE::log::info("McmStats: Stats page updated");
            }
        }
    }

    void updateTask()
    {
        g_updateQueued.store(false, std::memory_order_release);
        const bool refreshMenu = g_refreshMenu.exchange(false, std::memory_order_acq_rel);
        updateNow(refreshMenu);
    }
}

namespace DP::McmStats
{
    void RequestUpdate(bool a_refreshMenu)
    {
        if (a_refreshMenu) {
            g_refreshMenu.store(true, std::memory_order_release);
        }
        if (g_updateQueued.exchange(true, std::memory_order_acq_rel)) {
            return;
        }
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask(&updateTask);
        } else {
            updateTask();
        }
    }

    void ResetCache()
    {
        g_hasPushed = false;
        g_lastValues.clear();
        g_dispatchFailedLogged = false;
    }
}
