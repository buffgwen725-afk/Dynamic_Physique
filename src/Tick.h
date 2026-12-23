#pragma once

namespace DP::Tick
{
    // Installs the PlayerCharacter::Update hook. Call once after SKSE::Init.
    void Install();

    void MarkBodyDirty();
    void MarkFaceDirty();
    void SetRaceMenuOpen(bool a_open);
    void OnLoadGame();
}
