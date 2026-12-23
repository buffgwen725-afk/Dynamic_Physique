#pragma once

namespace DP::Widgets
{
    // Registers the Magelight HUD view. Safe to call more than once.
    bool Register();

    // Queues a state push to the HUD view (game thread, coalesced).
    void Refresh();

    // Invalidates cached state and refreshes after loading a game.
    void OnLoadGame();

    // Reapplies MCM HUD settings (visibility, placement, scale, labels).
    void OnConfigChanged();

    [[nodiscard]] bool IsAvailable() noexcept;
}
