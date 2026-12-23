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

    struct ActorCache
    {
        RE::FormID                            baseID{ 0 };
        std::unordered_map<std::string, float> fat;
        std::unordered_map<std::string, float> muscle;
    };

    std::unordered_map<RE::FormID, ActorCache> g_caches;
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

        // easeOut (default): same maximum at x=1, but steeper
        // in the mid range with easingPower > 2.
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
        // Negative weights let one layer (e.g. fat) reduce definition from
        // the base (e.g. abs) for a softer, more covered look.
        return (std::clamp)(raw, -a_settings.morphCap, a_settings.morphCap);
    }

    ActorCache& cacheFor(RE::Actor* a_actor)
    {
        const auto base = a_actor->GetActorBase();
        const auto baseID = base ? base->GetFormID() : 0;
        auto& cache = g_caches[a_actor->GetFormID()];
        if (cache.baseID != baseID) {
            cache = ActorCache{};
            cache.baseID = baseID;
        }
        return cache;
    }

    bool setMorphFallback(
        RE::Actor*           a_actor,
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
            static_cast<RE::TESObjectREFR*>(a_actor),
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

    void commitFallback(RE::Actor* a_actor)
    {
        auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!machine) {
            return;
        }

        auto* args = RE::MakeFunctionArguments(static_cast<RE::TESObjectREFR*>(a_actor));
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
        machine->DispatchStaticCall(
            RE::BSFixedString{ "NiOverride" },
            RE::BSFixedString{ "UpdateModelWeight" },
            args,
            callback);
    }

    bool setMorph(
        RE::Actor*             a_actor,
        IBodyMorphInterface*   a_interface,
        const std::string&     a_name,
        const char*            a_key,
        float                  a_value)
    {
        if (a_interface) {
            a_interface->SetMorph(a_actor, a_name.c_str(), a_key, a_value);
            return true;
        }

        if (!g_fallbackLogged) {
            g_fallbackLogged = true;
            SKSE::log::warn("BodyMorphs: using NiOverride fallback via VM");
        }
        return setMorphFallback(a_actor, a_name, a_key, a_value);
    }

    bool applySide(
        RE::Actor*                              a_actor,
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
                // Neutral base: do not write keys or touch morphs at score 0.
                continue;
            }
            if (hasCache && std::abs(it->second - target) < kValueEpsilon) {
                continue;
            }

            if (setMorph(a_actor, a_interface, slider.name, a_key, target)) {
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
        g_caches.clear();
    }

    void ResetActorCache(RE::Actor* a_actor)
    {
        if (a_actor) {
            g_caches.erase(a_actor->GetFormID());
        }
    }

    void ApplyToActor(
        RE::Actor* a_actor,
        float      a_fat,
        float      a_muscle,
        bool       a_resetKeys)
    {
        if (!a_actor || !a_actor->Is3DLoaded()) {
            return;
        }

        auto* actorBase = a_actor->GetActorBase();
        if (!actorBase) {
            return;
        }

        auto* body = RaceMenu::BodyMorph();
        bool hadKeys = false;

        if (a_resetKeys) {
            if (body) {
                hadKeys = body->HasBodyMorphKey(a_actor, kFatKey) ||
                          body->HasBodyMorphKey(a_actor, kMuscleKey);
                if (hadKeys) {
                    body->ClearBodyMorphKeys(a_actor, kFatKey);
                    body->ClearBodyMorphKeys(a_actor, kMuscleKey);
                }
            } else if (auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton()) {
                for (const char* key : { kFatKey, kMuscleKey }) {
                    auto* args = RE::MakeFunctionArguments(
                        static_cast<RE::TESObjectREFR*>(a_actor),
                        RE::BSFixedString{ key });
                    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
                    machine->DispatchStaticCall(
                        RE::BSFixedString{ "NiOverride" },
                        RE::BSFixedString{ "ClearBodyMorphKeys" },
                        args,
                        callback);
                }
                hadKeys = true;
            }
            g_caches.erase(a_actor->GetFormID());
        }

        const auto& config = Config::Get();
        const auto male = actorBase->GetSex() == RE::SEX::kMale;
        const auto& side = male ? config.body.male : config.body.female;

        auto& cache = cacheFor(a_actor);

        const auto fatChanged = applySide(
            a_actor, body, side.fat, kFatKey, a_fat, config.body, cache.fat);
        const auto muscleChanged = applySide(
            a_actor, body, side.muscle, kMuscleKey, a_muscle, config.body, cache.muscle);

        if (!fatChanged && !muscleChanged && !hadKeys) {
            return;
        }

        // UpdateModelWeight is the commit used by NiOverride/RaceMenu.
        // IActorUpdateManager remains available for future batching.
        if (body) {
            body->UpdateModelWeight(a_actor, false);
        } else {
            commitFallback(a_actor);
        }
    }

    void Apply(float a_fat, float a_muscle)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player) {
            ApplyToActor(player, a_fat, a_muscle);
        }
    }

    void ClearActor(RE::Actor* a_actor)
    {
        if (!a_actor) {
            return;
        }

        auto* body = RaceMenu::BodyMorph();
        if (body) {
            body->ClearBodyMorphKeys(a_actor, kFatKey);
            body->ClearBodyMorphKeys(a_actor, kMuscleKey);
            body->UpdateModelWeight(a_actor, false);
        } else {
            auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
            if (machine) {
                for (const char* key : { kFatKey, kMuscleKey }) {
                    auto* args = RE::MakeFunctionArguments(
                        static_cast<RE::TESObjectREFR*>(a_actor),
                        RE::BSFixedString{ key });
                    RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;
                    machine->DispatchStaticCall(
                        RE::BSFixedString{ "NiOverride" },
                        RE::BSFixedString{ "ClearBodyMorphKeys" },
                        args,
                        callback);
                }
                commitFallback(a_actor);
            }
        }

        g_caches.erase(a_actor->GetFormID());
    }

    void Clear()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return;
        }

        ClearActor(player);
        SKSE::log::info("BodyMorphs: keys {} and {} cleared", kFatKey, kMuscleKey);
    }
}
