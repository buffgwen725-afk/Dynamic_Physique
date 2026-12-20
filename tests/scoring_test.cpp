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

    auto& state = DP::State::Get();
    state.Reset();
    state.SetBaselineWeight(80.0f);

    // Comer solo lo necesario para el hambre no sube grasa, pero sí aporta
    // la pequeña fracción de músculo/proteína.
    state.AddFood(125.0f, 0.0f, 0.0);
    require(near(state.Fat(), 0.0f), "comer sin exceso no sube fat");
    require(state.Muscle() > 0.0f, "comida dentro del hambre aporta proteina");

    // Solo los puntos por encima del hambre suben la grasa.
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddFood(125.0f, 25.0f, 0.0);
    require(near(state.Fat(), 0.005f), "solo el exceso sube fat");
    require(near(state.Muscle(), 0.0025f), "el musculo usa los puntos totales");

    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddFood(125.0f, 125.0f, 0.0);
    require(state.Fat() > 0.0f, "food sube fat");
    require(state.Muscle() > 0.0f, "food sube algo de muscle");

    const auto fatAfterFood = state.Fat();
    const auto muscleAfterFood = state.Muscle();

    state.AddTraining(10.0f, 1.0);
    require(state.Muscle() > muscleAfterFood, "training sube muscle");
    require(state.Fat() < fatAfterFood, "training quema fat");

    const auto fatAfterTraining = state.Fat();
    const auto muscleAfterTraining = state.Muscle();

    // Cap diario: 25 puntos más llegan justo a 30; 100 no deben pasar.
    state.AddTraining(100.0f, 1.5);
    require(state.Muscle() > muscleAfterTraining, "segundo training sube muscle");
    const auto muscleAtCap = state.Muscle();
    state.AddTraining(10.0f, 2.0);
    require(near(state.Muscle(), muscleAtCap), "cap diario bloquea puntos extra");
    require(std::abs(state.LastTrainingGameHours() - 2.0) < 0.0001,
        "entrenar con cap lleno cuenta como actividad");

    // Decay tras muchos días.
    state.ApplyDecay(24.0 * 10.0);
    require(state.Fat() <= fatAfterTraining, "decay reduce fat");
    require(state.Muscle() <= muscleAtCap, "decay reduce muscle");

    // Clamps [0, 1].
    state.SetScores(-1.0f, 2.0f);
    require(near(state.Fat(), 0.0f), "fat clamp inferior");
    require(near(state.Muscle(), 1.0f), "muscle clamp superior");

    // Snapshot/restore.
    state.SetScores(0.4f, 0.6f);
    const auto snapshot = state.Save();
    state.SetScores(0.0f, 0.0f);
    state.Restore(snapshot);
    require(near(state.Fat(), 0.4f), "restore fat");
    require(near(state.Muscle(), 0.6f), "restore muscle");
    require(state.Initialized(), "restore initialized");

    // El decay de musculo solo debe contar desde que vence el retraso.
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.AddTraining(10.0f, 0.0);
    const auto muscleBeforeDecay = state.Muscle();
    state.ApplyDecay(96.0);
    require(near(state.Muscle(), muscleBeforeDecay - 0.001f, 0.0002f),
        "muscle decay empieza tras muscleDecayDelayDays");

    // La grasa no baja si el personaje esta cubierto (allowFatLoss=false).
    state.Reset();
    state.SetBaselineWeight(80.0f);
    state.SetScores(0.5f, 0.0f);
    state.ApplyDecay(0.0, false);
    state.ApplyDecay(24.0, false);
    require(near(state.Fat(), 0.5f), "cubierto: el decay no baja grasa");
    state.AddTraining(10.0f, 25.0, false);
    require(near(state.Fat(), 0.5f), "cubierto: entrenar no quema grasa");
    require(state.Muscle() > 0.0f, "cubierto: entrenar si sube musculo");
    state.AddTraining(10.0f, 26.0, true);
    require(state.Fat() < 0.5f, "hambriento: entrenar quema grasa");
    state.ApplyDecay(48.0, false);
    const auto fatFed = state.Fat();
    state.ApplyDecay(72.0, true);
    require(state.Fat() < fatFed, "hambriento: el decay baja grasa");

    std::puts("scoring_test: OK");
    return 0;
}
