#pragma once

class IBodyMorphInterface;
class IFaceMorphInterface;
class IActorUpdateManager;
class ICommandInterface;

namespace DP::RaceMenu
{
    // Pide las interfaces públicas a RaceMenu vía InterfaceExchangeMessage.
    // Es idempotente: si ya las tenemos, no vuelve a pedirlas.
    bool RequestInterfaces();

    // Punteros propiedad de RaceMenu; válidos durante la sesión.
    [[nodiscard]] IBodyMorphInterface* BodyMorph();
    [[nodiscard]] IFaceMorphInterface* FaceMorph();
    [[nodiscard]] IActorUpdateManager* ActorUpdates();
    [[nodiscard]] ICommandInterface* Commands();
    [[nodiscard]] bool Available();
}
