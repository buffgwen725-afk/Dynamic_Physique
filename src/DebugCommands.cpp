#include "DebugCommands.h"

#include "BodyMorphs.h"
#include "Config.h"
#include "Events.h"
#include "FaceMorphs.h"
#include "Food.h"
#include "NpcMorphs.h"
#include "RaceMenu.h"
#include "State.h"
#include "Tick.h"
#include "Widgets.h"

#include "racemenu/FaceMorphInterface.h"
#include "racemenu/IPluginInterface.h"

#include <RE/A/Actor.h>
#include <RE/C/Calendar.h>
#include <RE/C/Console.h>
#include <RE/C/ConsoleLog.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/S/Sexes.h>
#include <RE/T/TESNPC.h>
#include <RE/T/TESObjectREFR.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string_view>

namespace
{
    bool g_registered{ false };

    void print(const char* a_text)
    {
        if (auto* console = RE::ConsoleLog::GetSingleton()) {
            console->Print("%s", a_text);
        }
        SKSE::log::info("{}", a_text);
    }

    bool parseScore(const char* a_argument, float& a_out)
    {
        if (!a_argument || *a_argument == '\0') {
            return false;
        }

        char* end = nullptr;
        const auto value = std::strtof(a_argument, &end);
        if (end == a_argument || !std::isfinite(value)) {
            return false;
        }

        a_out = (std::clamp)(value, 0.0f, 1.0f);
        return true;
    }

    bool status(RE::TESObjectREFR*, const char*)
    {
        const auto& state = DP::State::Get();
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        const auto weight = actorBase ? actorBase->weight : 0.0f;
        const char* sex = actorBase && actorBase->GetSex() == RE::SEX::kMale ? "male" : "female";

        const char* provider = DP::Config::Get().food.provider == DP::FoodProvider::kLastSeed
                                   ? "lastseed"
                                   : "sunhelm";

        char hungerBuffer[32]{};
        float hunger = 0.0f;
        if (DP::Food::TryGetHunger(hunger)) {
            std::snprintf(hungerBuffer, sizeof(hungerBuffer), "%.1f", hunger);
        } else {
            std::snprintf(hungerBuffer, sizeof(hungerBuffer), "n/a");
        }

        char levelBuffer[16]{};
        int hungerLevel = 0;
        if (DP::Food::TryGetHungerLevel(hungerLevel)) {
            std::snprintf(levelBuffer, sizeof(levelBuffer), "%d", hungerLevel);
        } else {
            std::snprintf(levelBuffer, sizeof(levelBuffer), "n/a");
        }

        char buffer[1000]{};
        std::snprintf(buffer, sizeof(buffer),
            "DFM status: provider=%s fat=%.3f muscle=%.3f hunger=%s level=%s fatLoss=%s range=[0,1] baseWeight=%.2f currentWeight=%.2f sex=%s menu=%s pendingFat=%.4f pendingFatHours=%.2f pendingMuscle=%.4f npcRolls=%zu npcApplied=%zu npcRolling=%s",
            provider, state.Fat(), state.Muscle(), hungerBuffer, levelBuffer,
            DP::Food::IsHungryOrWorse() ? "yes" : "no",
            state.BaselineWeight(), weight, sex,
            DP::RaceMenu::Available() ? "ready" : "no-interface",
            state.PendingFat(), state.PendingFatHoursLeft(), state.PendingMuscle(),
            DP::NpcMorphs::RollCount(), DP::NpcMorphs::AppliedActorCount(),
            DP::NpcMorphs::RollJobActive() ? "yes" : "no");
        print(buffer);
        return true;
    }

    bool setFat(RE::TESObjectREFR*, const char* a_argument)
    {
        float value = 0.0f;
        if (!parseScore(a_argument, value)) {
            print("DFM: usage: skee dfm_setfat <0.0-1.0>");
            return false;
        }

        auto& state = DP::State::Get();
        state.SetScores(value, state.Muscle());
        DP::BodyMorphs::Apply(state.Fat(), state.Muscle());
        DP::FaceMorphs::Apply(state.Fat());
        DP::Tick::MarkBodyDirty();
        print("DFM: fat updated");
        return true;
    }

    bool setMuscle(RE::TESObjectREFR*, const char* a_argument)
    {
        float value = 0.0f;
        if (!parseScore(a_argument, value)) {
            print("DFM: usage: skee dfm_setmuscle <0.0-1.0>");
            return false;
        }

        auto& state = DP::State::Get();
        state.SetScores(state.Fat(), value);
        DP::BodyMorphs::Apply(state.Fat(), state.Muscle());
        DP::FaceMorphs::Apply(state.Fat());
        DP::Tick::MarkBodyDirty();
        print("DFM: muscle updated");
        return true;
    }

    bool sleep(RE::TESObjectREFR*, const char*)
    {
        auto* calendar = RE::Calendar::GetSingleton();
        const auto hours = calendar ? static_cast<double>(calendar->GetHoursPassed()) : 0.0;
        auto& state = DP::State::Get();
        state.ApplySleep(hours, DP::Food::IsHungryOrWorse());
        DP::BodyMorphs::Apply(state.Fat(), state.Muscle());
        DP::FaceMorphs::Apply(state.Fat());
        DP::Tick::MarkBodyDirty();
        DP::Widgets::Refresh();
        print("DFM: rest applied (gradual fat and pending muscle)");
        return true;
    }

    bool apply(RE::TESObjectREFR*, const char*)
    {
        const auto& state = DP::State::Get();
        DP::BodyMorphs::Apply(state.Fat(), state.Muscle());
        DP::FaceMorphs::Apply(state.Fat());
        print("DFM: morphs reapplied");
        return true;
    }

    bool clear(RE::TESObjectREFR*, const char*)
    {
        DP::FaceMorphs::Clear();
        DP::BodyMorphs::Clear();
        DP::NpcMorphs::ClearLoadedMorphs();
        print("DFM: player and NPC morphs cleared");
        return true;
    }

    bool reset(RE::TESObjectREFR*, const char*)
    {
        DP::FaceMorphs::Clear();
        DP::BodyMorphs::Clear();
        DP::NpcMorphs::ClearLoadedMorphs();
        DP::NpcMorphs::Reset();
        DP::State::Get().Reset();
        DP::Events::EnsureBaseline();
        DP::BodyMorphs::ResetCache();
        DP::Tick::MarkBodyDirty();
        DP::Tick::MarkFaceDirty();
        print("DFM: state reset");
        return true;
    }

    bool reload(RE::TESObjectREFR*, const char*)
    {
        DP::Config::Load();
        DP::Config::ResolveProvider();
        DP::Food::ResetHungerSample();
        DP::BodyMorphs::Clear();
        DP::FaceMorphs::Clear();
        DP::NpcMorphs::OnConfigReload();
        DP::Tick::MarkBodyDirty();
        DP::Tick::MarkFaceDirty();
        print("DFM: configuration reloaded");
        return true;
    }

    bool npcInfo(RE::TESObjectREFR*, const char*)
    {
        auto selected = RE::Console::GetSelectedRef();
        auto* actor = selected ? selected->As<RE::Actor>() : nullptr;
        if (!actor) {
            print("DFM npc: select an NPC in the console first");
            return false;
        }

        auto* base = actor->GetActorBase();
        if (!base) {
            print("DFM npc: actor has no base");
            return false;
        }

        DP::NpcMorphs::Roll roll{};
        const auto hasRoll = DP::NpcMorphs::FindRoll(base->GetFormID(), roll);
        char buffer[400]{};
        std::snprintf(buffer, sizeof(buffer),
            "DFM npc: ref=%08X base=%08X humanoid=%s roll=%s applied=%s fat=%.3f muscle=%.3f",
            actor->GetFormID(), base->GetFormID(),
            DP::NpcMorphs::IsHumanoidBase(base) ? "yes" : "no",
            hasRoll ? "yes" : "no",
            DP::NpcMorphs::IsActorApplied(actor->GetFormID()) ? "yes" : "no",
            roll.fat, roll.muscle);
        print(buffer);
        return true;
    }

    bool faceStatus(RE::TESObjectREFR*, const char*)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        if (!actorBase) {
            print("DFM face: player unavailable");
            return false;
        }

        auto* face = DP::RaceMenu::FaceMorph();
        if (!face) {
            print("DFM face: RaceMenu FaceMorph interface unavailable");
            return false;
        }

        const auto get = [&](const char* a_name) {
            return face->GetMorphValueByName(actorBase, SKEEFixedString{ a_name });
        };
        char buffer[512]{};
        std::snprintf(buffer, sizeof(buffer),
            "DFM face: fat=%.3f RANs_Weight=%.3f CME_CheeksBlow=%.3f CME_JawWidth=%.3f EFM_Cheek_Width=%.3f EFM_Jaw_Width=%.3f",
            DP::State::Get().Fat(), get("RANs_Weight"), get("CME_CheeksBlow"),
            get("CME_JawWidth"), get("EFM_Cheek_Width"), get("EFM_Jaw_Width"));
        print(buffer);
        return true;
    }

    bool weight(RE::TESObjectREFR*, const char*)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        if (!actorBase) {
            print("DFM: player unavailable");
            return false;
        }

        char buffer[256]{};
        std::snprintf(buffer, sizeof(buffer),
            "DFM: baseline=%.2f current=%.2f",
            DP::State::Get().BaselineWeight(), actorBase->weight);
        print(buffer);
        return true;
    }

    bool captureWeight(RE::TESObjectREFR*, const char*)
    {
        DP::Events::RefreshBaseline();
        char buffer[256]{};
        std::snprintf(buffer, sizeof(buffer),
            "DFM: baseline updated to %.2f", DP::State::Get().BaselineWeight());
        print(buffer);
        return true;
    }
}

namespace DP::DebugCommands
{
    void Register()
    {
        if (g_registered) {
            return;
        }

        auto* commands = RaceMenu::Commands();
        if (!commands) {
            SKSE::log::warn("DebugCommands: Command interface unavailable");
            return;
        }

        commands->RegisterCommand("dfm_status", "Dynamic Physique: current status", &status);
        commands->RegisterCommand("dfm_setfat", "Dynamic Physique: dfm_setfat <0-1>", &setFat);
        commands->RegisterCommand("dfm_setmuscle", "Dynamic Physique: dfm_setmuscle <0-1>", &setMuscle);
        commands->RegisterCommand("dfm_sleep", "Dynamic Physique: apply rest (test)", &sleep);
        commands->RegisterCommand("dfm_apply", "Dynamic Physique: reapply morphs", &apply);
        commands->RegisterCommand("dfm_clear", "Dynamic Physique: clear morphs", &clear);
        commands->RegisterCommand("dfm_reset", "Dynamic Physique: reset state", &reset);
        commands->RegisterCommand("dfm_reload", "Dynamic Physique: reload config.json", &reload);
        commands->RegisterCommand("dfm_weight", "Dynamic Physique: show Weight", &weight);
        commands->RegisterCommand("dfm_face", "Dynamic Physique: show extended face morphs", &faceStatus);
        commands->RegisterCommand("dfm_captureweight", "Dynamic Physique: set baseline to current Weight", &captureWeight);
        commands->RegisterCommand("dfm_npc", "Dynamic Physique: show selected NPC roll", &npcInfo);

        g_registered = true;
        SKSE::log::info("DebugCommands: dfm_* commands registered (use 'skee help' in console)");
    }
}
