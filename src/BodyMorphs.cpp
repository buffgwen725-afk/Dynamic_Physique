#include "BodyMorphs.h"

#include "Config.h"
#include "RaceMenu.h"

#include <cstdint>

#include "racemenu/IPluginInterface.h"

#include <RE/A/Actor.h>
#include <RE/B/BSFixedString.h>
#include <RE/B/BSTSmartPointer.h>
#include <RE/F/FunctionArguments.h>
#include <RE/I/IStackCallbackFunctor.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/S/Sexes.h>
#include <RE/T/TESNPC.h>
#include <RE/V/VirtualMachine.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <cmath>
#include <string>
#include <unordered_map>
#include <utility>

namespace
{
    constexpr const char* kFatKey = "DFM_Fat";
    constexpr const char* kMuscleKey = "DFM_Muscle";
    constexpr float       kValueEpsilon = 0.0005f;

    std::unordered_map<std::string, float> g_lastFat;
    std::unordered_map<std::string, float> g_lastMuscle;
    bool g_fallbackLogged{ false };

    float clamp01(float a_value)
    {
        return (std::clamp)(a_value, 0.0f, 1.0f);
    }

    float ease(const std::string& a_mode, float a_value, float a_power)
    {
        const auto x = clamp01(a_value);

        if (a_mode == "linear") {
            return x;
        }
        if (a_mode == "easeIn") {
            return x * x;
        }
        if (a_mode == "smoothstep") {
            return x * x * (3.0f - 2.0f * x);
        }

        // easeOut (por defecto): mismo máximo en x=1, pero más pronunciado
        // en el rango medio con easingPower > 2.
        const auto power = (std::max)(0.1f, a_power);
        return 1.0f - std::pow(1.0f - x, power);
    }

    float targetValue(float a_score, float a_weight, const DP::BodySettings& a_settings)
    {
        if (a_weight == 0.0f) {
            return 0.0f;
        }

        const auto shaped = ease(a_settings.easing, a_score, a_settings.easingPower);
        const auto raw = shaped * a_weight * a_settings.maxMorph;
        // Los pesos negativos permiten que una capa (p. ej. grasa) reduzca
        // definición de la base (p. ej. abdominales) para un aspecto más tapado.
        return (std::clamp)(raw, -a_settings.morphCap, a_settings.morphCap);
    }

    bool setMorphFallback(
        RE::PlayerCharacter* a_player,
        const std::string&   a_name,
        const char*          a_key,
        float                a_value)
    {
        auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!machine) {
            return false;
        }

        auto value = a_value;
        auto* args = RE::MakeFunctionArguments(
            static_cast<RE::TESObjectREFR*>(a_player),
            RE::BSFixedString{ a_name.c_str() },
            RE::BSFixedString{ a_key },
            std::move(value));
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        return machine->DispatchStaticCall(
            RE::BSFixedString{ "NiOverride" },
            RE::BSFixedString{ "SetBodyMorph" },
            args,
            callback);
    }

    void commitFallback(RE::PlayerCharacter* a_player)
    {
        auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!machine) {
            return;
        }

        auto* args = RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(a_player));
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        machine->DispatchStaticCall(
            RE::BSFixedString{ "NiOverride" },
            RE::BSFixedString{ "UpdateModelWeight" },
            args,
            callback);
    }

    bool setMorph(
        RE::PlayerCharacter*   a_player,
        IBodyMorphInterface*   a_interface,
        const std::string&     a_name,
        const char*            a_key,
        float                  a_value)
    {
        if (a_interface) {
            a_interface->SetMorph(a_player, a_name.c_str(), a_key, a_value);
            return true;
        }

        if (!g_fallbackLogged) {
            g_fallbackLogged = true;
            SKSE::log::warn("BodyMorphs: usando fallback NiOverride por VM");
        }
        return setMorphFallback(a_player, a_name, a_key, a_value);
    }

    bool applySide(
        RE::PlayerCharacter*                    a_player,
        IBodyMorphInterface*                    a_interface,
        const std::vector<DP::SliderWeight>&    a_sliders,
        const char*                             a_key,
        float                                   a_score,
        const DP::BodySettings&                 a_settings,
        std::unordered_map<std::string, float>& a_cache)
    {
        bool changed = false;

        for (const auto& slider : a_sliders) {
            if (slider.name.empty()) {
                continue;
            }

            const auto target = targetValue(a_score, slider.weight, a_settings);
            const auto it = a_cache.find(slider.name);
            const bool hasCache = it != a_cache.end();
            if (!hasCache && std::abs(target) < kValueEpsilon) {
                // Base neutra: no escribir claves ni tocar morphs en score 0.
                continue;
            }
            if (hasCache && std::abs(it->second - target) < kValueEpsilon) {
                continue;
            }

            if (setMorph(a_player, a_interface, slider.name, a_key, target)) {
                if (std::abs(target) < kValueEpsilon) {
                    a_cache.erase(slider.name);
                } else {
                    a_cache[slider.name] = target;
                }
                changed = true;
            }
        }

        return changed;
    }
}

namespace DP::BodyMorphs
{
    void ResetCache()
    {
        g_lastFat.clear();
        g_lastMuscle.clear();
    }

    void Apply(float a_fat, float a_muscle)
    {
        auto* body = RaceMenu::BodyMorph();

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Is3DLoaded()) {
            return;
        }

        auto* actorBase = player->GetActorBase();
        if (!actorBase) {
            return;
        }

        const auto& config = Config::Get();
        const auto male = actorBase->GetSex() == RE::SEX::kMale;
        const auto& side = male ? config.body.male : config.body.female;

        const auto fatChanged = applySide(
            player, body, side.fat, kFatKey, a_fat, config.body, g_lastFat);
        const auto muscleChanged = applySide(
            player, body, side.muscle, kMuscleKey, a_muscle, config.body, g_lastMuscle);

        if (!fatChanged && !muscleChanged) {
            return;
        }

        // UpdateModelWeight es el commit que usa NiOverride/RaceMenu.
        // IActorUpdateManager queda disponible para batching futuro.
        if (body) {
            body->UpdateModelWeight(player, false);
        } else {
            commitFallback(player);
        }
    }

    void Clear()
    {
        auto* body = RaceMenu::BodyMorph();

        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return;
        }

        if (body) {
            body->ClearBodyMorphKeys(player, kFatKey);
            body->ClearBodyMorphKeys(player, kMuscleKey);
            body->UpdateModelWeight(player, false);
        } else {
            auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (machine) {
                for (const char* key : { kFatKey, kMuscleKey }) {
                    auto* args = RE::MakeFunctionArguments(
                        static_cast<RE::TESObjectREFR*>(player),
                        RE::BSFixedString{ key });
                    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
                    machine->DispatchStaticCall(
                        RE::BSFixedString{ "NiOverride" },
                        RE::BSFixedString{ "ClearBodyMorphKeys" },
                        args,
                        callback);
                }
                commitFallback(player);
            }
        }

        ResetCache();
        SKSE::log::info("BodyMorphs: claves {} y {} limpiadas", kFatKey, kMuscleKey);
    }
}
