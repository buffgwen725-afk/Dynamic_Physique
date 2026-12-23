#include "FaceMorphs.h"

#include "Config.h"
#include "RaceMenu.h"
#include "State.h"

#include "racemenu/FaceMorphInterface.h"

#include <RE/B/BSFixedString.h>
#include <RE/B/BSTSmartPointer.h>
#include <RE/F/FormTypes.h>
#include <RE/F/FunctionArguments.h>
#include <RE/I/IStackCallbackFunctor.h>
#include <RE/P/PlayerCharacter.h>
#include <RE/T/TESNPC.h>
#include <RE/V/VirtualMachine.h>
#include <SKSE/Logger.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace
{
    constexpr std::size_t kMorphCount = RE::TESNPC::FaceData::Morphs::kTotal;
    std::unordered_set<std::string> g_missingMorphs;
    std::array<float, kMorphCount> g_lastApplied{};
    std::array<bool, kMorphCount> g_cacheValid{};

    float clamp01(float a_value)
    {
        return (std::clamp)(a_value, 0.0f, 1.0f);
    }

    float clampSigned(float a_value)
    {
        return (std::clamp)(a_value, -1.0f, 1.0f);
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
        const auto power = (std::max)(0.1f, a_power);
        return 1.0f - std::pow(1.0f - x, power);
    }

    std::optional<std::size_t> indexForName(std::string_view a_name)
    {
        using M = RE::TESNPC::FaceData::Morphs;

        if (a_name == "NoseLongShort") return M::kNose_LongShort;
        if (a_name == "NoseUpDown") return M::kNose_UpDown;
        if (a_name == "JawUpDown") return M::kJaw_UpDown;
        if (a_name == "JawNarrowWide" || a_name == "JawWidth") return M::kJaw_NarrowWide;
        if (a_name == "JawForwardBack") return M::kJaw_ForwardBack;
        if (a_name == "CheeksUpDown" || a_name == "Cheeks") return M::kCheeks_UpDown;
        if (a_name == "CheeksForwardBack") return M::kCheeks_ForwardBack;
        if (a_name == "EyesUpDown") return M::kEyes_UpDown;
        if (a_name == "EyesInOut") return M::kEyes_InOut;
        if (a_name == "BrowsUpDown") return M::kBrows_UpDown;
        if (a_name == "BrowsInOut") return M::kBrows_InOut;
        if (a_name == "BrowsForwardBack") return M::kBrows_ForwardBack;
        if (a_name == "LipsUpDown") return M::kLips_UpDown;
        if (a_name == "LipsInOut") return M::kLips_InOut;
        if (a_name == "ChinNarrowWide" || a_name == "ChinWidth") return M::kChin_NarrowWide;
        if (a_name == "ChinUpDown") return M::kChin_UpDown;
        if (a_name == "ChinUnderbiteOverbite" || a_name == "ChinBite") return M::kChin_UnderbiteOverbite;
        if (a_name == "EyesForwardBack") return M::kEyes_ForwardBack;

        return std::nullopt;
    }

    bool dispatchNiNodeUpdate(RE::Actor* a_actor)
    {
        auto* machine = RE::BSScript::Internal::VirtualMachine::GetSingleton();
        if (!machine || !a_actor) {
            return false;
        }

        auto* policy = machine->GetObjectHandlePolicy();
        if (!policy) {
            return false;
        }

        const auto handle = policy->GetHandleForObject(RE::FormType::ActorCharacter, a_actor);
        if (handle == policy->EmptyHandle()) {
            return false;
        }

        auto* args = RE::MakeFunctionArguments();
        RE::BSTSmartPointer<RE::BSScript::IStackCallbackFunctor> callback;

        if (machine->DispatchMethodCall2(
                handle,
                RE::BSFixedString{ "Actor" },
                RE::BSFixedString{ "QueueNiNodeUpdate" },
                args,
                callback)) {
            return true;
        }

        auto* fallbackArgs = RE::MakeFunctionArguments();
        return machine->DispatchMethodCall2(
            handle,
            RE::BSFixedString{ "ObjectReference" },
            RE::BSFixedString{ "QueueNiNodeUpdate" },
            fallbackArgs,
            callback);
    }

    void addWeights(
        const std::vector<DP::FaceWeight>& a_weights,
        float                              a_score,
        const DP::Config&                  a_config,
        std::array<float, kMorphCount>&    a_targets)
    {
        const auto shaped = ease(a_config.body.easing, a_score, a_config.body.easingPower);

        for (const auto& entry : a_weights) {
            const auto index = indexForName(entry.morph);
            if (!index || *index >= kMorphCount) {
                if (a_config.compat.logMissingMorphs && g_missingMorphs.insert(entry.morph).second) {
                    SKSE::log::warn("FaceMorphs: morph '{}' not recognized", entry.morph);
                }
                continue;
            }
            a_targets[*index] += shaped * entry.weight * a_config.face.maxDelta;
        }
    }

    void applyExtendedWeights(
        RE::TESNPC*       a_actorBase,
        float             a_score,
        const DP::Config& a_config,
        bool&             a_changed)
    {
        if (a_config.face.extended.empty()) {
            return;
        }

        auto* face = DP::RaceMenu::FaceMorph();
        if (!face) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                SKSE::log::warn("FaceMorphs: RaceMenu FaceMorph interface unavailable; skipping extended morphs");
            }
            return;
        }

        const auto shaped = ease(a_config.body.easing, a_score, a_config.body.easingPower);
        auto& state = DP::State::Get();

        for (const auto& entry : a_config.face.extended) {
            if (entry.morph.empty()) {
                continue;
            }

            const auto newDelta = clampSigned(shaped * entry.weight * a_config.face.maxDelta);
            const auto oldDelta = state.ExtendedFaceDelta(entry.morph);
            if (std::abs(newDelta - oldDelta) < 0.001f) {
                continue;
            }

            SKEEFixedString key{ entry.morph };
            const auto current = face->GetMorphValueByName(a_actorBase, key);
            const auto baseValue = clampSigned(current - oldDelta);
            const auto nextValue = clampSigned(baseValue + newDelta);
            const auto appliedDelta = nextValue - baseValue;

            if (std::abs(nextValue - current) >= 0.0001f) {
                face->SetMorphValue(a_actorBase, key, nextValue);
            }
            state.SetExtendedFaceDelta(entry.morph, appliedDelta);
            a_changed = true;
        }
    }
}

namespace DP::FaceMorphs
{
    void Apply(float a_fat)
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player || !player->Is3DLoaded()) {
            return;
        }

        auto* actorBase = player->GetActorBase();
        if (!actorBase) {
            return;
        }

        const auto& config = Config::Get();
        if (config.face.fat.empty() && config.face.extended.empty()) {
            return;
        }

        auto& state = State::Get();
        bool changed = false;

        if (actorBase->faceData && !config.face.fat.empty()) {
            std::array<float, kMorphCount> targets{};
            addWeights(config.face.fat, a_fat, config, targets);

            const auto externalTolerance = (std::max)(0.02f, config.timing.faceThreshold);

            for (std::size_t i = 0; i < kMorphCount; ++i) {
                auto& current = actorBase->faceData->morphs[i];
                auto oldDelta = state.FaceDelta(i);

                // If RaceMenu or another mod changed this morph since last time,
                // the current value is the new base and our previous delta is no
                // longer there. Not subtracting it prevents the face from drifting.
                const auto wasCached = g_cacheValid[i];
                const auto externalChange =
                    wasCached && std::abs(current - g_lastApplied[i]) > externalTolerance;
                if (externalChange) {
                    oldDelta = 0.0f;
                    state.SetFaceDelta(i, 0.0f);
                }
                if (!wasCached) {
                    g_lastApplied[i] = current;
                    g_cacheValid[i] = true;
                }

                const auto newDelta = clampSigned(targets[i]);
                if (std::abs(newDelta - oldDelta) < config.timing.faceThreshold) {
                    if (externalChange) {
                        g_lastApplied[i] = current;
                    }
                    continue;
                }

                const auto baseValue = clampSigned(current - oldDelta);
                const auto nextValue = clampSigned(baseValue + newDelta);
                const auto appliedDelta = nextValue - baseValue;

                current = nextValue;
                state.SetFaceDelta(i, appliedDelta);
                g_lastApplied[i] = nextValue;
                g_cacheValid[i] = true;
                changed = true;
            }
        }

        applyExtendedWeights(actorBase, a_fat, config, changed);

        if (!changed) {
            return;
        }

        if (!dispatchNiNodeUpdate(player)) {
            static bool logged = false;
            if (!logged) {
                logged = true;
                SKSE::log::warn("FaceMorphs: could not call QueueNiNodeUpdate");
            }
        }
    }

    void Clear()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* actorBase = player ? player->GetActorBase() : nullptr;
        if (!actorBase) {
            return;
        }

        auto& state = State::Get();
        bool changed = false;

        if (actorBase->faceData) {
            for (std::size_t i = 0; i < kMorphCount; ++i) {
                auto& current = actorBase->faceData->morphs[i];
                const auto oldDelta = state.FaceDelta(i);
                if (std::abs(oldDelta) >= 0.0001f) {
                    current = clampSigned(current - oldDelta);
                    state.SetFaceDelta(i, 0.0f);
                    changed = true;
                }
                g_lastApplied[i] = current;
                g_cacheValid[i] = true;
            }
        }

        if (auto* face = RaceMenu::FaceMorph()) {
            const auto extendedDeltas = state.ExtendedFaceDeltas();
            for (const auto& [name, oldDelta] : extendedDeltas) {
                if (std::abs(oldDelta) < 0.0001f) {
                    continue;
                }
                SKEEFixedString key{ name };
                const auto current = face->GetMorphValueByName(actorBase, key);
                const auto baseValue = clampSigned(current - oldDelta);
                if (std::abs(baseValue - current) >= 0.0001f) {
                    face->SetMorphValue(actorBase, key, baseValue);
                }
                state.SetExtendedFaceDelta(name, 0.0f);
                changed = true;
            }
        }

        if (changed) {
            dispatchNiNodeUpdate(player);
        }
    }

    void QueueNiNodeUpdate()
    {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (player) {
            dispatchNiNodeUpdate(player);
        }
    }

    void ResetCache()
    {
        g_lastApplied.fill(0.0f);
        g_cacheValid.fill(false);
    }
}
