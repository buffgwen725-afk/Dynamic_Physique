#pragma once

namespace DP::McmStats
{
    // Queues a stats refresh for the MCM Stats page. a_refreshMenu redraws
    // the open page when values changed (UIHOLD/MCM Helper RefreshMenu).
    void RequestUpdate(bool a_refreshMenu = false);

    // Clears cached strings (game load / config change).
    void ResetCache();
}
