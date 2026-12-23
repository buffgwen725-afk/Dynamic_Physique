#include "Config.h"
#include "State.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace
{
    DP::Config g_config;

    void require(bool a_condition, const char* a_message)
    {
        if (!a_condition) {
            std::fprintf(stderr, "FAIL: %s\n", a_message);
            std::exit(1);
        }
    }

    bool near(float a_value, float a_expected, float a_epsilon = 0.0001f)
    {
        return std::abs(a_value - a_expected) <= a_epsilon;
    }
}

namespace DP
{
    const Config& Config::Get()
    {
        return g_config;
    }
}

int main()
{
    g_config.state.fatGainPerPoint = 0.0002f;
    g_config.state.muscleGainPerTrainingPoint = 0.01f;
    g_config.state.muscleGainPerFoodPoint = 0.00002f;
    g_config.state.fatBurnPerTrainingPoint = 0.0005f;
    g_config.state.fatDecayPerDay = 0.002f;
    g_config.state.muscleDecayPerDay = 0.001f;
    g_config.state.muscleDecayDelayDays = 3.0f;
    g_config.state.dailyTrainingCap = 30.0f;
    g_config.state.fatGainCurve = 1.0f;
    g_config.state.muscleGainCurve = 1.0f;
    g_config.state.fatAbsorptionHours = 8.0f;

    auto& state = DP::State::Get();
    state.Reset();
    state.SetBaselineWeight(80.0f);

    // Eating only enough to satisfy hunger does not raise fat; protein stays
    // pending until sleep.
    state.AddFood(125.0f, 0.0f, 0.0);
    require(near(state.Fat(), 0.0f), "eating without excess does not raise fat");
    require(near(state.Muscle(), 0.0f), "food protein does not raise muscle immediately");
    require(near(state.PendingMuscle(), 0.0025f), "food protein remains pending");
    require(near(state.EstimatedPendingMuscleGain(), 0.0025f), "pending muscle estimate");
    state.ApplySleep(0.0, true);
    require(near(state.Muscle(), 0.0025f), "sleep applies food protein");
    require(near(state.PendingMuscle(), 0.0f), "sleep clears pending muscle");

    // Excess food raises fat gradually, not all at once.
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddFood(125.0f, 25.0f, 0.0);
    require(near(state.Fat(), 0.0f), "food excess does not raise fat all at once");
    require(near(state.PendingFat(), 0.005f), "excess remains as pending fat");
    require(near(state.PendingFatHoursLeft(), 8.0f), "initial absorption time");
    require(near(state.PendingMuscle(), 0.0025f), "muscle uses total points");
    state.ApplyDecay(4.0, false);
    require(near(state.Fat(), 0.0025f), "half is absorbed halfway through");
    require(near(state.PendingFat(), 0.0025f), "the other half remains pending");
    require(near(state.PendingFatHoursLeft(), 4.0f), "4 hours of absorption remain");
    state.ApplyDecay(8.0, false);
    require(near(state.Fat(), 0.005f), "all is absorbed once the time completes");
    require(near(state.PendingFat(), 0.0f), "no pending fat remains");

    // Full meal + sleep: all fat is absorbed over the sleep hours and pending
    // muscle is applied.
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddFood(125.0f, 125.0f, 0.0);
    state.ApplySleep(24.0, false);
    require(near(state.Fat(), 0.025f), "full meal raises fat after absorption");
    require(near(state.PendingFat(), 0.0f), "sleep completes absorption");
    require(near(state.Muscle(), 0.0025f), "sleep applies pending protein");

    // With fatAbsorptionHours=0 absorption is immediate (compatibility).
    g_config.state.fatAbsorptionHours = 0.0f;
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddFood(125.0f, 125.0f, 0.0);
    require(near(state.Fat(), 0.025f), "absorption 0 = instant");
    require(near(state.PendingFat(), 0.0f), "absorption 0 leaves no pending fat");
    g_config.state.fatAbsorptionHours = 8.0f;

    // Training: muscle accumulates for sleep, fat burn is immediate. The daily
    // cap limits points.
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.SetScores(0.1f, 0.0f);
    state.AddTraining(10.0f, 0.0, true);
    require(near(state.Muscle(), 0.0f), "training does not raise muscle immediately");
    require(near(state.PendingMuscle(), 0.1f), "training accumulates pending muscle");
    require(near(state.Fat(), 0.095f), "training burns fat immediately");
    state.AddTraining(100.0f, 1.5, true);
    require(near(state.PendingMuscle(), 0.3f), "daily cap limits training points");
    require(near(state.Fat(), 0.085f, 0.0002f), "second training burns fat up to the cap");
    state.AddTraining(10.0f, 2.0, true);
    require(near(state.PendingMuscle(), 0.3f), "daily cap blocks extra points");
    require(std::abs(state.LastTrainingGameHours() - 2.0) < 0.0001,
        "training at full cap still counts as activity");
    state.ApplySleep(2.0, true);
    require(near(state.Muscle(), 0.3f), "sleep applies training muscle");
    require(near(state.PendingMuscle(), 0.0f), "sleep clears training muscle");
    state.ApplySleep(2.0, true);
    require(near(state.Muscle(), 0.3f), "sleep with no pending gain does not change muscle");

    // Decay after many days (muscle decay starts after muscleDecayDelayDays).
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddTraining(10.0f, 0.0, false);
    state.ApplySleep(0.0, false);
    const auto muscleBeforeDecay = state.Muscle();
    state.ApplyDecay(96.0, false);
    require(near(state.Muscle(), muscleBeforeDecay - 0.001f, 0.0002f),
        "muscle decay starts after muscleDecayDelayDays");

    // Fat does not decrease while the character is fed (allowFatLoss=false).
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.SetScores(0.5f, 0.0f);
    state.ApplyDecay(0.0, false);
    state.ApplyDecay(24.0, false);
    require(near(state.Fat(), 0.5f), "fed: decay does not lower fat");
    state.AddTraining(10.0f, 25.0, false);
    require(near(state.Fat(), 0.5f), "fed: training does not burn fat");
    require(near(state.Muscle(), 0.0f), "fed: training waits for sleep");
    state.ApplySleep(25.0, false);
    require(state.Muscle() > 0.0f, "fed: sleep applies muscle");
    state.AddTraining(10.0f, 26.0, true);
    require(state.Fat() < 0.5f, "hungry: training burns fat");
    state.ApplyDecay(48.0, false);
    const auto fatFed = state.Fat();
    state.ApplyDecay(72.0, true);
    require(state.Fat() < fatFed, "hungry: decay lowers fat");

    // Clamps [0, 1].
    state.SetScores(-1.0f, 2.0f);
    require(near(state.Fat(), 0.0f), "fat lower clamp");
    require(near(state.Muscle(), 1.0f), "muscle upper clamp");

    // Snapshot/restore includes pending progress.
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddFood(125.0f, 125.0f, 5.0);
    const auto snapshot = state.Save();
    state.SetScores(0.4f, 0.6f);
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.Restore(snapshot);
    require(near(state.Fat(), snapshot.fat), "restore fat");
    require(near(state.Muscle(), snapshot.muscle), "restore muscle");
    require(near(state.PendingFat(), snapshot.pendingFat), "restore pending fat");
    require(near(state.PendingFatHoursLeft(), snapshot.pendingFatHoursLeft), "restore pending fat hours");
    require(near(state.PendingMuscle(), snapshot.pendingMuscle), "restore pending muscle");
    require(state.Initialized(), "restore initialized");

    std::puts("scoring_test: OK");
    return 0;
}
