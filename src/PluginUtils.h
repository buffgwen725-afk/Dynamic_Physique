#pragma once

#include <RE/T/TESDataHandler.h>

#include <string_view>

namespace DP
{
    // Checks both regular and light (ESL-flagged) loaded plugins. CommonLib's
    // LookupLoadedModByName only searches the regular plugin list.
    [[nodiscard]] inline bool IsPluginLoaded(std::string_view a_pluginName)
    {
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return false;
        }
        return data->LookupLoadedModByName(a_pluginName) != nullptr ||
               data->LookupLoadedLightModByName(a_pluginName) != nullptr;
    }
}
