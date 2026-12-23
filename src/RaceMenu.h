#pragma once

class IBodyMorphInterface;
class IFaceMorphInterface;
class IActorUpdateManager;
class ICommandInterface;

namespace DP::RaceMenu
{
    // Requests RaceMenu's public interfaces via InterfaceExchangeMessage.
    // Idempotent: if we already have them, it does not request them again.
    bool RequestInterfaces();

    // Pointers owned by RaceMenu; valid for the session.
    [[nodiscard]] IBodyMorphInterface* BodyMorph();
    [[nodiscard]] IFaceMorphInterface* FaceMorph();
    [[nodiscard]] IActorUpdateManager* ActorUpdates();
    [[nodiscard]] ICommandInterface* Commands();
    [[nodiscard]] bool Available();
}
