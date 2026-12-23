#include "Widgets.h"

#include "Config.h"
#include "State.h"

#include "third_party/MagelightUI_API.h"

#include <RE/P/PlayerCharacter.h>
#include <RE/U/UI.h>
#include <SKSE/API.h>
#include <SKSE/Logger.h>

#include "third_party/json.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <string_view>

namespace
{
    using Json = nlohmann::json;

    const MAGELIGHT_API::MagelightApi4* g_api{ nullptr };
    MAGELIGHT_API::ModId                g_modId{ 0 };
    MAGELIGHT_API::ViewId               g_view{ 0 };
    std::atomic<bool>           g_registered{ false };
    std::atomic<bool>           g_pushQueued{ false };
    std::atomic<bool>           g_unavailableLogged{ false };
    std::string                 g_lastPayload;
    bool                        g_domReady{ false };

    std::filesystem::path GameRoot()
    {
        wchar_t buffer[32768]{};
        const auto length = GetModuleFileNameW(nullptr, buffer,
            static_cast<DWORD>(std::size(buffer)));
        if (length == 0 || length >= std::size(buffer)) {
            return {};
        }
        return std::filesystem::path(buffer).parent_path();
    }

    std::filesystem::path HudPagePath()
    {
        const auto root = GameRoot();
        if (root.empty()) {
            return {};
        }
        return root / "Data" / "Magelight" / "DynamicPhysique" /
               "views" / "hud" / "index.html";
    }

    bool magelightAvailable()
    {
        return GetModuleHandleW(L"Magelight.dll") != nullptr;
    }

    // Same menus that suppress the HUD in Magelight/UIHOLD and OMilkEconomy.
    // "SkyParkour" is not included: it is a persistent menu from the list and
    // must not hide the HUD during normal gameplay.
    bool isBlockingMenuOpen()
    {
        auto* ui = RE::UI::GetSingleton();
        if (!ui) {
            return false;
        }
        if (ui->GameIsPaused()) {
            return true;
        }
        constexpr std::string_view kBlockingMenus[]{
            "MainMenu",
            "Loading Menu",
            "Fader Menu",
            "BarterMenu",
            "Book Menu",
            "Console",
            "ContainerMenu",
            "FavoritesMenu",
            "GiftMenu",
            "InventoryMenu",
            "Journal Menu",
            "LevelUpMenu",
            "Lockpicking Menu",
            "MagicMenu",
            "MapMenu",
            "MessageBoxMenu",
            "Mod Manager Menu",
            "Mod Configuration Menu",
            "Mod Configuration",
            "UIHOLD Mod Settings",
            "UIHOLD Mod settings",
            "Mod Settings",
            "Sleep/Wait Menu",
            "StatsMenu",
            "Training Menu",
            "Tutorial Menu",
            "TweenMenu",
            "RaceSex Menu",
            "Dialogue Menu",
            "Crafting Menu",
            "Smithing Menu",
            "Enchantment Menu",
            "CustomMenu"
        };
        for (const auto name : kBlockingMenus) {
            if (ui->IsMenuOpen(name)) {
                return true;
            }
        }
        return false;
    }

    int iconState(double a_percent)
    {
        if (a_percent >= 100.0) return 4;
        if (a_percent >= 75.0) return 3;
        if (a_percent >= 50.0) return 2;
        if (a_percent >= 25.0) return 1;
        return 0;
    }

    Json BuildHudJson()
    {
        const auto& hud = DP::Config::Get().hud;
        Json j;
        j["x"] = hud.x;
        j["y"] = hud.y;
        j["scale"] = (std::clamp)(hud.scalePercent / 100.0 * 1.5, 0.5, 3.0);
        j["numberMode"] = hud.labelMode;
        j["visible"] = false;
        j["fat"] = { { "state", 0 }, { "percent", 0.0 }, { "visible", false } };
        j["muscle"] = { { "state", 0 }, { "percent", 0.0 }, { "visible", false } };

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return j;
        }

        const auto& state = DP::State::Get();
        const auto fatPercent = static_cast<double>(state.Fat()) * 100.0;
        const auto musclePercent = static_cast<double>(state.Muscle()) * 100.0;
        const bool visible = hud.showHud && !isBlockingMenuOpen() &&
                             (hud.showFat || hud.showMuscle);

        j["visible"] = visible;
        j["fat"] = {
            { "state", iconState(fatPercent) },
            { "percent", fatPercent },
            { "visible", visible && hud.showFat }
        };
        j["muscle"] = {
            { "state", iconState(musclePercent) },
            { "percent", musclePercent },
            { "visible", visible && hud.showMuscle }
        };
        return j;
    }

    void PushHudState()
    {
        if (!g_view || !g_domReady) {
            return;
        }
        auto text = BuildHudJson().dump();
        if (text == g_lastPayload) {
            return;
        }
        if (g_api) {
            g_api->InteropCall(g_view, "setHudState", text.c_str());
            g_lastPayload = std::move(text);
        }
    }

    void OnHudDomReady(MAGELIGHT_API::ViewId a_view)
    {
        if (a_view != g_view) {
            return;
        }
        g_domReady = true;
        g_lastPayload.clear();
        // ViewDomReady allows InteropCall directly; do not queue AddTask from
        // the host callback.
        PushHudState();
    }

    void PushTask()
    {
        g_pushQueued.store(false, std::memory_order_release);
        PushHudState();
    }
}

namespace DP::Widgets
{
    bool Register()
    {
        if (g_registered.load(std::memory_order_acquire)) {
            return true;
        }

        if (!magelightAvailable()) {
            if (!g_unavailableLogged.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::info(
                    "Widgets: Magelight UI not installed; HUD widgets disabled");
            }
            return false;
        }

        if (!g_api) {
            g_api = MAGELIGHT_API::RequestApi4();
        }
        if (!g_api) {
            if (!g_unavailableLogged.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::warn(
                    "Widgets: Magelight too old or unavailable; HUD widgets disabled");
            }
            return false;
        }

        const auto page = HudPagePath();
        if (page.empty() || !std::filesystem::exists(page)) {
            if (!g_unavailableLogged.exchange(true, std::memory_order_acq_rel)) {
                SKSE::log::error("Widgets: HUD page not found: {}", page.string());
            }
            return false;
        }

        if (!g_modId) {
            MAGELIGHT_API::ModDesc desc{};
            desc.size = sizeof(desc);
            desc.modId = "DynamicPhysique";
            desc.displayName = "Dynamic Physique";
            desc.modVersion = 10000;
            desc.minHostVersion = MAGELIGHT_API::PackVersion(0, 10, 0);
            desc.callbackThread = MAGELIGHT_API::CallbackThread::GameThread;
            const auto result = g_api->RegisterMod(&desc, &g_modId);
            if (result != MAGELIGHT_API::Result::Ok) {
                if (!g_unavailableLogged.exchange(true, std::memory_order_acq_rel)) {
                    SKSE::log::warn("Widgets: Magelight rejected the module ({})",
                        static_cast<int>(result));
                }
                return false;
            }
        }

        const auto pageString = page.string();
        MAGELIGHT_API::ViewDesc viewDesc{};
        viewDesc.size = sizeof(viewDesc);
        viewDesc.name = "hud";
        viewDesc.htmlPath = pageString.c_str();
        viewDesc.fullscreen = true;
        viewDesc.clickThrough = true;
        viewDesc.startVisible = true;
        viewDesc.layer = MAGELIGHT_API::Layer::Popup;
        viewDesc.onDomReady = OnHudDomReady;
        const auto viewResult = g_api->CreateViewEx(g_modId, &viewDesc, &g_view);
        if (viewResult != MAGELIGHT_API::Result::Ok || !g_view) {
            SKSE::log::error("Widgets: Magelight rejected the HUD view: {}",
                g_api->GetLastErrorMessage(g_modId));
            return false;
        }

        g_api->ShowView(g_view, true);
        g_domReady = false;
        g_lastPayload.clear();
        g_registered.store(true, std::memory_order_release);
        SKSE::log::info("Widgets: Magelight HUD view registered ({})", page.string());
        return true;
    }

    void Refresh()
    {
        if (!g_registered.load(std::memory_order_acquire)) {
            return;
        }
        if (g_pushQueued.exchange(true, std::memory_order_acq_rel)) {
            return;
        }
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddTask(&PushTask);
        } else {
            PushTask();
        }
    }

    void OnLoadGame()
    {
        g_lastPayload.clear();
        Refresh();
    }

    void OnConfigChanged()
    {
        g_lastPayload.clear();
        Refresh();
    }

    bool IsAvailable() noexcept
    {
        return g_view != 0;
    }
}
