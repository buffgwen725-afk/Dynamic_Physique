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
#include <cmath>
#include <string>
#include <unordered_set>

namespace
{
    std::unordered_set<std::string> g_missingKeywords;
    std::unordered_set<std::string> g_missingFormLists;

    bool g_sunHelmChecked{ false };
    bool g_sunHelmLoaded{ false };
    bool g_sunHelmLookupDone{ false };
    RE::TESGlobal* g_sunHelmHungerGlobal{ nullptr };
    RE::TESQuest* g_sunHelmHungerQuest{ nullptr };
    int g_sunHelmLastActiveState{ -1 };

    struct LastSeedState
    {
        bool           loadedChecked{ false };
        bool           loaded{ false };
        bool           resolved{ false };
        RE::TESGlobal* running{ nullptr };
        RE::TESGlobal* hunger{ nullptr };
        RE::TESGlobal* hungerLevel{ nullptr };
        RE::TESGlobal* hungerMax{ nullptr };
        RE::TESGlobal* hungerEnabled{ nullptr };
    };
    LastSeedState g_lastSeed;
    int g_lastSeedLastActiveState{ -1 };

    float g_hungerSample{ -1.0f };

    bool isLastSeedProvider()
    {
        return DP::Config::Get().food.provider == DP::FoodProvider::kLastSeed;
    }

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

    bool lastSeedLoaded()
    {
        if (!g_lastSeed.loadedChecked) {
            g_lastSeed.loadedChecked = true;
            auto* data = RE::TESDataHandler::GetSingleton();
            g_lastSeed.loaded = data && data->LookupLoadedModByName("LastSeed.esp") != nullptr;
            if (!g_lastSeed.loaded) {
                SKSE::log::warn(
                    "Food: LastSeed.esp no detectado; los tiers de Last Seed no resolverán. "
                    "Instala Last Seed o usa la variante SunHelm en el FOMOD.");
            }
        }
        return g_lastSeed.loaded;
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

    bool listHasAnyForms(const RE::BGSListForm* a_list)
    {
        if (!a_list) {
            return false;
        }
        if (a_list->forms.size() > 0) {
            return true;
        }
        return a_list->scriptAddedTempForms && a_list->scriptAddedTempForms->size() > 0;
    }

    // Last Seed copy sus listas base (BASE) a las listas de runtime al
    // arrancar. Antes de que eso ocurra las listas de runtime están vacías,
    // así que se consulta la lista BASE como respaldo. Si la lista de
    // runtime ya tiene contenido, se usa solo esa para respetar reclasificaciones.
    bool lastSeedFormListHas(const std::string& a_spec, RE::TESForm* a_form)
    {
        auto* runtime = resolveFormList(a_spec);
        if (runtime && runtime->HasForm(a_form)) {
            return true;
        }
        if (runtime && listHasAnyForms(runtime)) {
            return false;
        }

        const auto baseSpec = a_spec + "BASE";
        if (auto* base = resolveFormList(baseSpec)) {
            return base->HasForm(a_form);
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
            if (isLastSeedProvider()) {
                if (lastSeedFormListHas(spec, a_form)) {
                    return true;
                }
            } else if (auto* formList = resolveFormList(spec);
                       formList && formList->HasForm(a_form)) {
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
            if (alchemy->IsFood()) {
                return true;
            }
        }
        if (auto* ingredient = a_form->As<RE::IngredientItem>()) {
            if (ingredient->IsFood()) {
                return true;
            }
        }
        return false;
    }

    bool lastSeedListedFood(RE::TESForm* a_form)
    {
        // Last Seed only classifies potions (AlchemyItem) as food.
        if (!a_form || !a_form->As<RE::AlchemyItem>()) {
            return false;
        }
        const auto& config = DP::Config::Get().food;
        for (const auto& tier : config.tiers) {
            for (const auto& spec : tier.formLists) {
                if (lastSeedFormListHas(spec, a_form)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool tierMatches(RE::TESForm* a_form, const DP::FoodTier& a_tier)
    {
        for (const auto& keywordSpec : a_tier.keywords) {
            if (hasKeyword(a_form, resolveKeyword(keywordSpec))) {
                return true;
            }
        }
        for (const auto& formListSpec : a_tier.formLists) {
            if (isLastSeedProvider()) {
                if (lastSeedFormListHas(formListSpec, a_form)) {
                    return true;
                }
            } else {
                if (auto* formList = resolveFormList(formListSpec);
                    formList && formList->HasForm(a_form)) {
                    return true;
                }
            }
        }
        return false;
    }

    float tierPoints(const DP::FoodTier& a_tier)
    {
        if (isLastSeedProvider() && !a_tier.amountGlobal.empty()) {
            if (auto* amount = RE::TESForm::LookupByEditorID<RE::TESGlobal>(a_tier.amountGlobal)) {
                return (std::max)(0.0f, amount->value);
            }
        }
        return a_tier.points;
    }

    void resolveSunHelmHungerForms()
    {
        if (g_sunHelmLookupDone) {
            return;
        }
        if (!RE::TESDataHandler::GetSingleton()) {
            return;
        }
        g_sunHelmLookupDone = true;

        g_sunHelmHungerGlobal = RE::TESForm::LookupByEditorID<RE::TESGlobal>("_SHCurrentHungerLevel");
        g_sunHelmHungerQuest = RE::TESForm::LookupByEditorID<RE::TESQuest>("_SHHungerQuest");

        if (!g_sunHelmHungerGlobal || !g_sunHelmHungerQuest) {
            if (sunHelmLoaded()) {
                SKSE::log::warn(
                    "Food: SunHelm cargado pero faltan '_SHCurrentHungerLevel' o '_SHHungerQuest'; "
                    "el hambre no se podrá descontar");
            }
        }
    }

    void resolveLastSeedForms()
    {
        if (g_lastSeed.resolved) {
            return;
        }
        if (!RE::TESDataHandler::GetSingleton()) {
            return;
        }
        g_lastSeed.resolved = true;
        if (!lastSeedLoaded()) {
            return;
        }

        g_lastSeed.running = RE::TESForm::LookupByEditorID<RE::TESGlobal>("LastSeedRunning");
        g_lastSeed.hunger = RE::TESForm::LookupByEditorID<RE::TESGlobal>("_Seed_AttributeHunger");
        g_lastSeed.hungerLevel = RE::TESForm::LookupByEditorID<RE::TESGlobal>("_Seed_HungerLevel");
        g_lastSeed.hungerMax = RE::TESForm::LookupByEditorID<RE::TESGlobal>("_Seed_AttributeHungerMax");
        g_lastSeed.hungerEnabled = RE::TESForm::LookupByEditorID<RE::TESGlobal>("_Seed_Setting_SystemEnabled_Hunger");

        if (!g_lastSeed.running || !g_lastSeed.hunger) {
            SKSE::log::warn(
                "Food: Last Seed cargado pero faltan 'LastSeedRunning' o '_Seed_AttributeHunger'; "
                "el hambre no se podrá descontar");
        }
    }

    bool lastSeedHungerActive()
    {
        resolveLastSeedForms();
        if (!g_lastSeed.running || !g_lastSeed.hunger) {
            return false;
        }
        if (static_cast<int>(std::lround(g_lastSeed.running->value)) != 2) {
            return false;
        }
        if (g_lastSeed.hungerEnabled &&
            static_cast<int>(std::lround(g_lastSeed.hungerEnabled->value)) != 2) {
            return false;
        }
        return true;
    }

    bool readSunHelmHunger(float& a_out)
    {
        resolveSunHelmHungerForms();
        if (!g_sunHelmHungerGlobal || !g_sunHelmHungerQuest || !g_sunHelmHungerQuest->IsRunning()) {
            if (g_sunHelmLastActiveState != 0) {
                g_sunHelmLastActiveState = 0;
                if (g_sunHelmHungerGlobal && g_sunHelmHungerQuest) {
                    SKSE::log::info("Food: hambre de SunHelm inactiva");
                }
            }
            return false;
        }

        a_out = (std::max)(0.0f, g_sunHelmHungerGlobal->value);
        if (g_sunHelmLastActiveState != 1) {
            g_sunHelmLastActiveState = 1;
            SKSE::log::info("Food: hambre de SunHelm activa (escala 0-1000)");
        }
        return true;
    }

    bool readLastSeedHunger(float& a_out)
    {
        resolveLastSeedForms();
        if (!lastSeedHungerActive()) {
            if (g_lastSeedLastActiveState != 0) {
                g_lastSeedLastActiveState = 0;
                if (g_lastSeed.loaded) {
                    SKSE::log::info("Food: hambre de Last Seed inactiva");
                }
            }
            return false;
        }

        a_out = (std::max)(0.0f, g_lastSeed.hunger->value);
        if (g_lastSeed.hungerMax) {
            a_out = (std::min)(a_out, (std::max)(1.0f, g_lastSeed.hungerMax->value));
        }
        if (g_lastSeedLastActiveState != 1) {
            g_lastSeedLastActiveState = 1;
            SKSE::log::info("Food: hambre de Last Seed activa (escala 0-120)");
        }
        return true;
    }

    bool readActiveHunger(float& a_out)
    {
        if (isLastSeedProvider()) {
            return readLastSeedHunger(a_out);
        }
        return readSunHelmHunger(a_out);
    }
}

namespace DP::Food
{
    bool IsFood(RE::TESForm* a_form)
    {
        if (isFoodForm(a_form)) {
            return true;
        }
        return isLastSeedProvider() && lastSeedListedFood(a_form);
    }

    float PointsFor(RE::TESForm* a_form)
    {
        if (!IsFood(a_form)) {
            return 0.0f;
        }

        const auto& config = Config::Get().food;
        if (isLastSeedProvider()) {
            resolveLastSeedForms();
            if (!lastSeedLoaded()) {
                return 0.0f;
            }
        } else {
            sunHelmLoaded();
        }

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
            if (tierMatches(a_form, tier)) {
                points = (std::max)(points, tierPoints(tier));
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
        // script OnObjectEquipped del mod de supervivencia reste el hambre.
        // La última muestra por frame es el valor previo a la comida; si el
        // global ya bajó, el máximo recupera el hambre que había antes de comer.
        auto hungerBefore = current;
        if (g_hungerSample >= 0.0f) {
            hungerBefore = (std::max)(hungerBefore, g_hungerSample);
        }

        const auto excess = (std::max)(0.0f, a_points - hungerBefore);
        // Aproxima el hambre restante para que dos comidas muy seguidas no
        // cuenten contra el mismo hambre si el mod aún no actualizó el global.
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

    bool TryGetHunger(float& a_out)
    {
        return readActiveHunger(a_out);
    }

    bool TryGetHungerLevel(int& a_out)
    {
        if (!isLastSeedProvider() || !lastSeedHungerActive() || !g_lastSeed.hungerLevel) {
            return false;
        }
        a_out = static_cast<int>(std::lround(g_lastSeed.hungerLevel->value));
        return true;
    }
}
