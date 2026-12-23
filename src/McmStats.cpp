#include "McmStats.h"

#include "Config.h"
#include "Food.h"
#include "State.h"

#include <RE/B/BSFixedString.h>
#include <RE/B/BSTSmartPointer.h>
#include <RE/C/Calendar.h>
#include <RE/F/FormTypes.h>
#include <RE/F/FunctionArguments.h>
#include <RE/I/IStackCallbackFunctor.h>
#include <RE/I/IObjectHandlePolicy.h>
#include <RE/P/PlayerCharacter.h>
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

namespace
{
    struct StatLine
    {
        const char* id;
        std::string value;
    };

    std::array<std::string, 8> g_lastValues;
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

    std::array<StatLine, 8> buildStatLines()
    {
        const auto& state = DP::State::Get();

        std::string pendingFat = formatPercent(state.EstimatedPendingFatGain());
        if (state.PendingFat() > 0.00001f && state.PendingFatHoursLeft() > 0.05f) {
            char suffix[32]{};
            std::snprintf(suffix, sizeof(suffix), " (~%.1f h)",
                static_cast<double>(state.PendingFatHoursLeft()));
            pendingFat += suffix;
        }

        return std::array<StatLine, 8>{ {
            { "sStatsFat:Stats", formatScoreWithStage(state.Fat(), fatStage(state.Fat())) },
            { "sStatsMuscle:Stats", formatScoreWithStage(state.Muscle(), muscleStage(state.Muscle())) },
            { "sStatsPendingFat:Stats", std::move(pendingFat) },
            { "sStatsPendingMuscle:Stats", formatPercent(state.EstimatedPendingMuscleGain()) },
            { "sStatsTraining:Stats", buildTrainingValue() },
            { "sStatsHunger:Stats", buildHungerValue() },
            { "sStatsWeight:Stats", buildWeightValue() },
            { "sStatsProvider:Stats",
                DP::Config::Get().food.provider == DP::FoodProvider::kLastSeed
                    ? "Last Seed"
                    : "SunHelm" }
        } };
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
        g_lastValues = {};
        g_dispatchFailedLogged = false;
    }
}
