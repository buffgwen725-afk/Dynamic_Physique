#pragma once

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace DP
{
    struct SliderWeight
    {
        std::string name;
        float       weight{ 0.0f };
    };

    struct FaceWeight
    {
        std::string morph;
        float       weight{ 0.0f };
    };

    struct BodySide
    {
        std::vector<SliderWeight> fat;
        std::vector<SliderWeight> muscle;
    };

    enum class FoodProvider
    {
        kSunHelm,
        kLastSeed
    };

    struct FoodTier
    {
        std::string              name;
        float                    points{ 0.0f };
        std::string              amountGlobal;
        std::vector<std::string> keywords;
        std::vector<std::string> formLists;
    };

    struct StateSettings
    {
        float fatGainPerPoint{ 0.00050f };
        float muscleGainPerTrainingPoint{ 0.02000f };
        float muscleGainPerFoodPoint{ 0.00004f };
        float fatBurnPerTrainingPoint{ 0.00200f };
        float fatDecayPerDay{ 0.01000f };
        float muscleDecayPerDay{ 0.01000f };
        float muscleDecayDelayDays{ 2.0f };
        float dailyTrainingCap{ 30.0f };
        float fatGainCurve{ 1.0f };
        float muscleGainCurve{ 1.0f };
        float fatAbsorptionHours{ 8.0f };
    };

    struct FoodProfile
    {
        float                 fatLossMinHunger{ 0.0f };
        std::vector<FoodTier> tiers;
    };

    struct FoodSettings
    {
        FoodProvider                            provider{ FoodProvider::kLastSeed };
        bool                                    autoProvider{ true };
        float                                   defaultPoints{ 10.0f };
        float                                   fatLossMinHunger{ 40.0f };
        std::vector<FoodTier>                   tiers;
        std::vector<std::string>                ignoreKeywords;
        std::vector<std::string>                ignoreFormLists;
        std::unordered_map<std::string, float>  itemOverrides;
        FoodProfile                             lastSeedProfile;
        FoodProfile                             sunHelmProfile;
    };

    struct ExerciseSettings
    {
        bool                                   useSkillXpTraining{ true };
        bool                                   useSkillTreeHoldTraining{ true };
        std::unordered_map<std::string, float> skills;
    };

    struct BodySettings
    {
        BodySide female;
        BodySide male;
        float    maxMorph{ 1.0f };
        float    morphCap{ 1.25f };
        std::string easing{ "easeOut" };
        float    easingPower{ 2.5f };
    };

    struct FaceSettings
    {
        std::vector<FaceWeight> fat;
        std::vector<FaceWeight> extended;
        float                   maxDelta{ 0.5f };
    };

    struct TimingSettings
    {
        int   bodyDebounceMs{ 250 };
        float faceThreshold{ 0.01f };
        float faceMinHours{ 12.0f };
        float tickSeconds{ 0.25f };
    };

    struct CompatSettings
    {
        std::string pumpingIronPlugin{ "PumpingIron.esp" };
        bool        restoreWeightAfterSleep{ true };
        bool        obeyRaceMenuOpen{ true };
        bool        logMissingMorphs{ false };
    };

    struct HudSettings
    {
        bool showHud{ true };
        bool showFat{ true };
        bool showMuscle{ true };
        int  labelMode{ 1 };  // 0 = none, 1 = percent
        int  x{ 1220 };
        int  y{ 675 };
        int  scalePercent{ 60 };
    };

    struct NpcSettings
    {
        bool  enabled{ true };
        float fatMin{ 0.0f };
        float fatMax{ 0.5f };
        float muscleMin{ 0.0f };
        float muscleMax{ 0.5f };
    };

    class Config
    {
    public:
        static bool Load();
        static bool ResolveProvider();
        static void ReloadMCM();
        static const Config& Get();

        [[nodiscard]] static std::filesystem::path Path();

        StateSettings    state;
        FoodSettings     food;
        ExerciseSettings exercise;
        BodySettings     body;
        FaceSettings     face;
        TimingSettings   timing;
        CompatSettings   compat;
        HudSettings      hud;
        NpcSettings      npc;
        int              schemaVersion{ 1 };

    private:
        static void ApplyDefaults(Config& a_config);
    };
}
