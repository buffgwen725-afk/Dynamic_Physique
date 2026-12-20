#pragma once

namespace DP::Tick
{
    // Instala el hook de PlayerCharacter::Update. Llamar una vez tras SKSE::Init.
    void Install();

    void MarkBodyDirty();
    void MarkFaceDirty();
    void SetRaceMenuOpen(bool a_open);
    void OnLoadGame();
}
