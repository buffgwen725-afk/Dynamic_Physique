#include "RaceMenu.h"

#include <cstdint>

#include "racemenu/FaceMorphInterface.h"
#include "racemenu/IPluginInterface.h"

#include <SKSE/API.h>
#include <SKSE/Logger.h>

#include "Tick.h"

namespace
{
    IBodyMorphInterface* g_bodyMorph{ nullptr };
    IFaceMorphInterface* g_faceMorph{ nullptr };
    IActorUpdateManager* g_actorUpdates{ nullptr };
    ICommandInterface* g_commands{ nullptr };

    // RaceMenu registra su listener bajo el nombre del plugin. Probamos los
    // nombres conocidos y, por último, broadcast.
    const char* const kReceivers[]{
        "skee64",
        "skee64.dll",
        "RaceMenu",
        "RaceMenu.esp",
        nullptr
    };
}

namespace DP::RaceMenu
{
    bool RequestInterfaces()
    {
        if (g_bodyMorph && g_faceMorph && g_commands) {
            return true;
        }

        auto* messaging = SKSE::GetMessagingInterface();
        if (!messaging) {
            SKSE::log::error("RaceMenu: SKSE messaging interface no disponible");
            return false;
        }

        for (const auto* receiver : kReceivers) {
            InterfaceExchangeMessage message{};
            const bool dispatched = messaging->Dispatch(
                InterfaceExchangeMessage::kMessage_ExchangeInterface,
                &message,
                sizeof(message),
                receiver);

            if (!dispatched || !message.interfaceMap) {
                continue;
            }

            auto* body = message.interfaceMap->QueryInterface("BodyMorph");
            if (body) {
                auto* candidate = static_cast<IBodyMorphInterface*>(body);
                const auto version = candidate->GetVersion();
                if (version < IBodyMorphInterface::kPluginVersion2) {
                    SKSE::log::warn(
                        "RaceMenu: BodyMorph v{} demasiado antiguo; se usa el fallback NiOverride",
                        version);
                } else {
                    g_bodyMorph = candidate;
                    SKSE::log::info(
                        "RaceMenu: BodyMorph v{} obtenido (receptor '{}')",
                        version,
                        receiver ? receiver : "<broadcast>");
                }
            }

            auto* updates = message.interfaceMap->QueryInterface("ActorUpdateManager");
            if (updates) {
                g_actorUpdates = static_cast<IActorUpdateManager*>(updates);
                SKSE::log::info(
                    "RaceMenu: ActorUpdateManager v{} obtenido",
                    g_actorUpdates->GetVersion());
            }

            auto* face = message.interfaceMap->QueryInterface("FaceMorph");
            if (face) {
                auto* candidate = static_cast<IFaceMorphInterface*>(face);
                const auto version = candidate->GetVersion();
                g_faceMorph = candidate;
                SKSE::log::info("RaceMenu: FaceMorph v{} obtenido (receptor '{}')", version, receiver ? receiver : "<broadcast>");
            }

            auto* commands = message.interfaceMap->QueryInterface("Command");
            if (commands) {
                auto* candidate = static_cast<ICommandInterface*>(commands);
                const auto version = candidate->GetVersion();
                // RaceMenu expone Command con GetVersion() = 0; sigue siendo
                // válida para registrar los comandos dfm_*.
                g_commands = candidate;
                SKSE::log::info("RaceMenu: Command v{} obtenido", version);
            }

            if (g_bodyMorph) {
                DP::Tick::MarkBodyDirty();
                DP::Tick::MarkFaceDirty();
                if (!g_actorUpdates) {
                    SKSE::log::warn(
                        "RaceMenu: ActorUpdateManager no disponible; "
                        "se usará UpdateModelWeight directo");
                }
                return true;
            }
        }

        SKSE::log::warn(
            "RaceMenu: BodyMorph no disponible. "
            "¿RaceMenu/skee64 cargado y con BodyMorph habilitado?");
        return false;
    }

    IBodyMorphInterface* BodyMorph()
    {
        return g_bodyMorph;
    }

    IFaceMorphInterface* FaceMorph()
    {
        return g_faceMorph;
    }

    IActorUpdateManager* ActorUpdates()
    {
        return g_actorUpdates;
    }

    ICommandInterface* Commands()
    {
        return g_commands;
    }

    bool Available()
    {
        return g_bodyMorph != nullptr;
    }
}
