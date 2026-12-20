#include "Food.h"

#include "Config.h"

#include <RE/A/AlchemyItem.h>
#include <RE/B/BGSKeyword.h>
#include <RE/B/BGSListForm.h>
#include <RE/I/IngredientItem.h>
#include <RE/T/TESDataHandler.h>
#include <RE/T/TESForm.h>
#include <RE/T/TESGlobal.h>
#include <RE/T/TESQuest.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <cctype>
#include <string>
#include <unordered_set>

namespace
{
    std::unordered_set<std::string> g_missingKeywords;
    std::unordered_set<std::string> g_missingFormLists;
    bool g_sunHelmChecked{ false };
    bool g_sunHelmLoaded{ false };

    bool g_hungerLookupDone{ false };
    RE::TESGlobal* g_hungerGlobal{ nullptr };
    RE::TESQuest* g_hungerQuest{ nullptr };
    float g_hungerSample{ -1.0f };
    int g_lastHungerActiveState{ -1 };

    bool sunHelmLoaded()
    {
        if (!g_sunHelmChecked) {
            g_sunHelmChecked = true;
            auto* data = RE::TESDataHandler::GetSingleton();
            g_sunHelmLoaded = data && data->LookupLoadedModByName("SunHelmSurvival.esp") != nullptr;
            if (!g_sunHelmLoaded) {
                SKSE::log::warn(
                    "Food: SunHelmSurvival.esp no detectado; los tiers _SH_* no resolverán. "
                    "Usa defaultPoints o tiers propios si no usas SunHelm.");
            }
        }
        return g_sunHelmLoaded;
    }

    RE::BGSKeyword* resolveKeyword(const std::string& a_spec)
    {
        if (a_spec.empty()) {
            return nullptr;
        }

        // Formato "Plugin.esp:0x001234".
        const auto colon = a_spec.rfind(':');
        if (colon != std::string::npos && colon + 1 < a_spec.size()) {
            auto plugin = a_spec.substr(0, colon);
            auto hex = a_spec.substr(colon + 1);
            if (hex.size() > 2 && (hex[0] == '0') && (hex[1] == 'x' || hex[1] == 'X')) {
                try {
                    const auto localID = static_cast<RE::FormID>(std::stoul(hex, nullptr, 16));
                    if (auto* data = RE::TESDataHandler::GetSingleton()) {
                        auto* keyword = data->LookupForm<RE::BGSKeyword>(localID, plugin);
                        if (keyword) {
                            return keyword;
                        }
                    }
                } catch (const std::exception&) {
                    SKSE::log::warn("Food: FormID inválido '{}' en keyword '{}'", hex, a_spec);
                }
            }
        }

        // EditorID.
        if (auto* keyword = RE::TESForm::LookupByEditorID<RE::BGSKeyword>(a_spec)) {
            return keyword;
        }

        if (g_missingKeywords.insert(a_spec).second) {
            SKSE::log::debug("Food: keyword '{}' no encontrada", a_spec);
        }
        return nullptr;
    }

    RE::BGSListForm* resolveFormList(const std::string& a_spec)
    {
        if (a_spec.empty()) {
            return nullptr;
        }

        const auto colon = a_spec.rfind(':');
        if (colon != std::string::npos && colon + 1 < a_spec.size()) {
            auto plugin = a_spec.substr(0, colon);
            auto hex = a_spec.substr(colon + 1);
            if (hex.size() > 2 && (hex[0] == '0') && (hex[1] == 'x' || hex[1] == 'X')) {
                try {
                    const auto localID = static_cast<RE::FormID>(std::stoul(hex, nullptr, 16));
                    if (auto* data = RE::TESDataHandler::GetSingleton()) {
                        auto* formList = data->LookupForm<RE::BGSListForm>(localID, plugin);
                        if (formList) {
                            return formList;
                        }
                    }
                } catch (const std::exception&) {
                    SKSE::log::warn("Food: FormID inválido '{}' en formlist '{}'", hex, a_spec);
                }
            }
        }

        if (auto* formList = RE::TESForm::LookupByEditorID<RE::BGSListForm>(a_spec)) {
            return formList;
        }

        if (g_missingFormLists.insert(a_spec).second) {
            SKSE::log::debug("Food: formlist '{}' no encontrada", a_spec);
        }
        return nullptr;
    }

    bool hasKeyword(RE::TESForm* a_form, RE::BGSKeyword* a_keyword)
    {
        if (!a_form || !a_keyword) {
            return false;
        }

        if (auto* alchemy = a_form->As<RE::AlchemyItem>()) {
            return alchemy->HasKeyword(a_keyword);
        }
        if (auto* ingredient = a_form->As<RE::IngredientItem>()) {
            return ingredient->HasKeyword(a_keyword);
        }
        return false;
    }

    bool isIgnored(RE::TESForm* a_form, const DP::FoodSettings& a_settings)
    {
        for (const auto& spec : a_settings.ignoreKeywords) {
            if (hasKeyword(a_form, resolveKeyword(spec))) {
                return true;
            }
        }
        for (const auto& spec : a_settings.ignoreFormLists) {
            auto* list = resolveFormList(spec);
            if (list && list->HasForm(a_form)) {
                return true;
            }
        }
        return false;
    }

    bool isFoodForm(RE::TESForm* a_form)
    {
        if (!a_form) {
            return false;
        }
        if (auto* alchemy = a_form->As<RE::AlchemyItem>()) {
            return alchemy->IsFood();
        }
        if (auto* ingredient = a_form->As<RE::IngredientItem>()) {
            return ingredient->IsFood();
        }
        return false;
    }

    void resolveHungerForms()
    {
        if (g_hungerLookupDone) {
            return;
        }
        if (!RE::TESDataHandler::GetSingleton()) {
            return;
        }
        g_hungerLookupDone = true;

        g_hungerGlobal = RE::TESForm::LookupByEditorID<RE::TESGlobal>("_SHCurrentHungerLevel");
        g_hungerQuest = RE::TESForm::LookupByEditorID<RE::TESQuest>("_SHHungerQuest");

        if (!g_hungerGlobal || !g_hungerQuest) {
            if (sunHelmLoaded()) {
                SKSE::log::warn(
                    "Food: SunHelm cargado pero faltan '_SHCurrentHungerLevel' o '_SHHungerQuest'; "
                    "el hambre no se podrá descontar");
            }
        }
    }

    bool readActiveHunger(float& a_out)
    {
        resolveHungerForms();
        if (!g_hungerGlobal || !g_hungerQuest || !g_hungerQuest->IsRunning()) {
            if (g_lastHungerActiveState != 0) {
                g_lastHungerActiveState = 0;
                if (g_hungerGlobal && g_hungerQuest) {
                    SKSE::log::info("Food: hambre de SunHelm inactiva");
                }
            }
            return false;
        }

        a_out = (std::max)(0.0f, g_hungerGlobal->value);
        if (g_lastHungerActiveState != 1) {
            g_lastHungerActiveState = 1;
            SKSE::log::info("Food: hambre de SunHelm activa");
        }
        return true;
    }
}

namespace DP::Food
{
    bool IsFood(RE::TESForm* a_form)
    {
        return isFoodForm(a_form);
    }

    float PointsFor(RE::TESForm* a_form)
    {
        if (!isFoodForm(a_form)) {
            return 0.0f;
        }

        sunHelmLoaded();

        const auto& config = Config::Get().food;
        if (isIgnored(a_form, config)) {
            return 0.0f;
        }

        if (const char* editorID = a_form->GetFormEditorID(); editorID && *editorID) {
            const auto it = config.itemOverrides.find(editorID);
            if (it != config.itemOverrides.end()) {
                return it->second;
            }
        }

        float points = 0.0f;
        for (const auto& tier : config.tiers) {
            for (const auto& keywordSpec : tier.keywords) {
                if (hasKeyword(a_form, resolveKeyword(keywordSpec))) {
                    points = (std::max)(points, tier.points);
                }
            }
            for (const auto& formListSpec : tier.formLists) {
                auto* formList = resolveFormList(formListSpec);
                if (formList && formList->HasForm(a_form)) {
                    points = (std::max)(points, tier.points);
                }
            }
        }

        return points > 0.0f ? points : config.defaultPoints;
    }

    void SampleHunger()
    {
        float current = 0.0f;
        if (readActiveHunger(current)) {
            g_hungerSample = current;
        } else {
            g_hungerSample = -1.0f;
        }
    }

    float ExcessPointsFor(float a_points)
    {
        if (a_points <= 0.0f) {
            return 0.0f;
        }

        float current = 0.0f;
        if (!readActiveHunger(current)) {
            g_hungerSample = -1.0f;
            return a_points;
        }

        // El evento TESEquipEvent puede llegar antes o después de que el
        // script OnObjectEquipped de SunHelm reste el hambre. La última
        // muestra por frame es el valor previo a la comida; si el global ya
        // bajó, el máximo recupera el hambre que había antes de comer.
        auto hungerBefore = current;
        if (g_hungerSample >= 0.0f) {
            hungerBefore = (std::max)(hungerBefore, g_hungerSample);
        }

        const auto excess = (std::max)(0.0f, a_points - hungerBefore);
        // Aproxima el hambre restante para que dos comidas muy seguidas no
        // cuenten contra el mismo hambre si SunHelm aún no actualizó el global.
        g_hungerSample = (std::max)(0.0f, hungerBefore - a_points);
        return excess;
    }

    bool IsHungryOrWorse()
    {
        float current = 0.0f;
        if (!readActiveHunger(current)) {
            return true;
        }
        return current >= Config::Get().food.fatLossMinHunger;
    }

    void ResetHungerSample()
    {
        g_hungerSample = -1.0f;
    }

    bool TryGetSunHelmHunger(float& a_out)
    {
        return readActiveHunger(a_out);
    }
}
