#include "Config.h"
#include "DebugCommands.h"
#include "Events.h"
#include "McmStats.h"
#include "NpcMorphs.h"
#include "RaceMenu.h"
#include "Serialization.h"
#include "SkillTraining.h"
#include "Tick.h"
#include "Widgets.h"

#include <SKSE/SKSE.h>
#include <SKSE/Logger.h>

namespace
{
    void OnSKSEMessage(SKSE::MessagingInterface::Message* a_message)
    {
        if (!a_message) {
            return;
        }

        switch (a_message->type) {
        case SKSE::MessagingInterface::kPostPostLoad:
            DP::RaceMenu::RequestInterfaces();
            DP::DebugCommands::Register();
            DP::SkillTraining::InstallSkillTreeHold();
            DP::Events::Register();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            DP::Config::ResolveProvider();
            DP::SkillTraining::InstallSkillTreeHold();
            DP::RaceMenu::RequestInterfaces();
            DP::DebugCommands::Register();
            DP::Events::Register();
            DP::Events::EnsureBaseline();
            DP::Tick::MarkBodyDirty();
            DP::Widgets::Register();
            DP::McmStats::ResetCache();
            DP::McmStats::RequestUpdate(false);
            break;

        case SKSE::MessagingInterface::kNewGame:
        case SKSE::MessagingInterface::kPostLoadGame:
            DP::Config::ResolveProvider();
            DP::RaceMenu::RequestInterfaces();
            DP::DebugCommands::Register();
            DP::Events::Register();
            DP::Events::EnsureBaseline();
            DP::Tick::OnLoadGame();
            DP::NpcMorphs::OnGameLoaded();
            DP::Tick::MarkBodyDirty();
            DP::Widgets::Register();
            DP::Widgets::OnLoadGame();
            DP::McmStats::ResetCache();
            DP::McmStats::RequestUpdate(false);
            break;

        default:
            break;
        }
    }
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
    if (!a_skse) {
        return false;
    }

    SKSE::Init(a_skse);
    SKSE::log::init();

    SKSE::log::info("DynamicPhysique: loading plugin v1.1.8");

    DP::Config::Load();
    DP::Tick::Install();
    DP::SkillTraining::Install();
    DP::Serialization::Register();
    if (auto* papyrus = SKSE::GetPapyrusInterface()) {
        if (!papyrus->Register(DP::NpcMorphs::RegisterPapyrus)) {
            SKSE::log::warn("DynamicPhysique: could not register DPH_Native Papyrus functions");
        }
    } else {
        SKSE::log::warn("DynamicPhysique: Papyrus interface unavailable; MCM reroll button disabled");
    }

    auto* messaging = SKSE::GetMessagingInterface();
    if (!messaging) {
        SKSE::log::error("DynamicPhysique: SKSE messaging interface unavailable");
        return false;
    }

    if (!messaging->RegisterListener(OnSKSEMessage)) {
        SKSE::log::error("DynamicPhysique: could not register SKSE listener");
        return false;
    }

    DP::RaceMenu::RequestInterfaces();
    DP::DebugCommands::Register();
    DP::Events::Register();

    SKSE::log::info("DynamicPhysique: plugin initialized");
    return true;
}
