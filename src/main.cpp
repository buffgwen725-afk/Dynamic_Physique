#include "Config.h"
#include "DebugCommands.h"
#include "Events.h"
#include "RaceMenu.h"
#include "Serialization.h"
#include "Tick.h"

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
            DP::Events::Register();
            break;

        case SKSE::MessagingInterface::kDataLoaded:
            DP::RaceMenu::RequestInterfaces();
            DP::DebugCommands::Register();
            DP::Events::Register();
            DP::Events::EnsureBaseline();
            DP::Tick::MarkBodyDirty();
            break;

        case SKSE::MessagingInterface::kNewGame:
        case SKSE::MessagingInterface::kPostLoadGame:
            DP::RaceMenu::RequestInterfaces();
            DP::DebugCommands::Register();
            DP::Events::Register();
            DP::Events::EnsureBaseline();
            DP::Tick::OnLoadGame();
            DP::Tick::MarkBodyDirty();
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

    SKSE::log::info("DynamicPhysique: cargando plugin v1.0.0");

    DP::Config::Load();
    DP::Tick::Install();
    DP::Serialization::Register();

    auto* messaging = SKSE::GetMessagingInterface();
    if (!messaging) {
        SKSE::log::error("DynamicPhysique: SKSE messaging interface no disponible");
        return false;
    }

    if (!messaging->RegisterListener(OnSKSEMessage)) {
        SKSE::log::error("DynamicPhysique: no se pudo registrar el listener SKSE");
        return false;
    }

    DP::RaceMenu::RequestInterfaces();
    DP::DebugCommands::Register();
    DP::Events::Register();

    SKSE::log::info("DynamicPhysique: plugin inicializado");
    return true;
}
