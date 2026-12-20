#include "State.h"

#include "Config.h"

#include <algorithm>
#include <cmath>

namespace
{
    float clampScore(float a_value)
    {
        return (std::clamp)(a_value, 0.0f, 1.0f);
    }

    int dayFromHours(double a_hours)
    {
        return static_cast<int>(a_hours / 24.0);
    }

    float diminishing(float a_gain, float a_score, float a_curve)
    {
        const auto remaining = (std::max)(0.0f, 1.0f - a_score);
        return a_gain * std::pow(remaining, (std::max)(0.1f, a_curve));
    }
}

namespace DP
{
    State& State::Get()
    {
        static State state;
        return state;
    }

    void State::Reset()
    {
        fat_ = 0.0f;
        muscle_ = 0.0f;
        lastUpdateGameHours_ = -1.0;
        lastTrainingGameHours_ = 0.0;
        dailyTrainingPoints_ = 0.0f;
        dailyTrainingDay_ = -1;
        baselineWeight_ = 0.0f;
        initialized_ = false;
        lastFaceDelta_.fill(0.0f);
        extendedFaceDelta_.clear();
    }

    void State::AddFood(float a_totalPoints, float a_excessPoints, double a_gameHours, bool a_allowFatLoss)
    {
        if (a_totalPoints <= 0.0f) {
            return;
        }

        ApplyDecay(a_gameHours, a_allowFatLoss);

        const auto& settings = Config::Get().state;
        const auto excessPoints = (std::clamp)(a_excessPoints, 0.0f, a_totalPoints);

        if (excessPoints > 0.0f) {
            const auto fatGain = excessPoints * settings.fatGainPerPoint;
            fat_ += diminishing(fatGain, fat_, settings.fatGainCurve);
        }

        const auto muscleGain = a_totalPoints * settings.muscleGainPerFoodPoint;
        muscle_ += diminishing(muscleGain, muscle_, settings.muscleGainCurve);

        Clamp();
    }

    void State::AddTraining(float a_points, double a_gameHours, bool a_allowFatLoss)
    {
        if (a_points <= 0.0f) {
            return;
        }

        ApplyDecay(a_gameHours, a_allowFatLoss);

        const auto& settings = Config::Get().state;

        const auto day = dayFromHours(a_gameHours);
        if (day != dailyTrainingDay_) {
            dailyTrainingDay_ = day;
            dailyTrainingPoints_ = 0.0f;
        }

        const auto capRemaining = (std::max)(0.0f, settings.dailyTrainingCap - dailyTrainingPoints_);
        const auto allowed = (std::min)(a_points, capRemaining);
        if (allowed <= 0.0f) {
            // Aunque el cap diario bloquee la ganancia, el jugador sigue
            // entrenando: no debe empezar el decay por inactividad.
            lastTrainingGameHours_ = a_gameHours;
            return;
        }

        dailyTrainingPoints_ += allowed;
        lastTrainingGameHours_ = a_gameHours;

        const auto muscleGain = allowed * settings.muscleGainPerTrainingPoint;
        muscle_ += diminishing(muscleGain, muscle_, settings.muscleGainCurve);

        if (a_allowFatLoss) {
            fat_ -= allowed * settings.fatBurnPerTrainingPoint;
        }

        Clamp();
    }

    void State::ApplyDecay(double a_gameHours, bool a_allowFatLoss)
    {
        if (lastUpdateGameHours_ < 0.0) {
            lastUpdateGameHours_ = a_gameHours;
            return;
        }

        const auto elapsedHours = a_gameHours - lastUpdateGameHours_;
        if (elapsedHours <= 0.0) {
            return;
        }

        const auto elapsedDays = elapsedHours / 24.0;
        const auto& settings = Config::Get().state;

        if (a_allowFatLoss) {
            fat_ -= settings.fatDecayPerDay * static_cast<float>(elapsedDays);
        }

        // El músculo solo decae desde que se cumple el retraso, no desde el
        // inicio del intervalo. Si ya estaba en decay, se cuenta desde el
        // ultimo update.
        const auto muscleDecayDelayHours = settings.muscleDecayDelayDays * 24.0;
        const auto muscleDecayStart = (std::max)(lastUpdateGameHours_, lastTrainingGameHours_ + muscleDecayDelayHours);
        const auto muscleDecayHours = a_gameHours - muscleDecayStart;
        if (muscleDecayHours > 0.0) {
            muscle_ -= settings.muscleDecayPerDay * static_cast<float>(muscleDecayHours / 24.0);
        }

        lastUpdateGameHours_ = a_gameHours;
        Clamp();
    }

    void State::SetScores(float a_fat, float a_muscle)
    {
        fat_ = clampScore(a_fat);
        muscle_ = clampScore(a_muscle);
    }

    void State::SetBaselineWeight(float a_weight)
    {
        baselineWeight_ = a_weight;
        initialized_ = true;
    }

    void State::SetFaceDelta(std::size_t a_index, float a_delta)
    {
        if (a_index < lastFaceDelta_.size()) {
            lastFaceDelta_[a_index] = a_delta;
        }
    }

    float State::FaceDelta(std::size_t a_index) const
    {
        return a_index < lastFaceDelta_.size() ? lastFaceDelta_[a_index] : 0.0f;
    }

    void State::SetExtendedFaceDelta(const std::string& a_name, float a_delta)
    {
        if (a_name.empty()) {
            return;
        }
        if (std::abs(a_delta) < 0.0001f) {
            extendedFaceDelta_.erase(a_name);
        } else {
            extendedFaceDelta_[a_name] = a_delta;
        }
    }

    float State::ExtendedFaceDelta(const std::string& a_name) const
    {
        const auto it = extendedFaceDelta_.find(a_name);
        return it != extendedFaceDelta_.end() ? it->second : 0.0f;
    }

    StateSnapshot State::Save() const
    {
        StateSnapshot snapshot;
        snapshot.fat = fat_;
        snapshot.muscle = muscle_;
        snapshot.lastUpdateGameHours = lastUpdateGameHours_;
        snapshot.lastTrainingGameHours = lastTrainingGameHours_;
        snapshot.dailyTrainingPoints = dailyTrainingPoints_;
        snapshot.dailyTrainingDay = dailyTrainingDay_;
        snapshot.baselineWeight = baselineWeight_;
        snapshot.lastFaceDelta = lastFaceDelta_;
        snapshot.extendedFaceDelta = extendedFaceDelta_;
        snapshot.initialized = initialized_;
        return snapshot;
    }

    void State::Restore(const StateSnapshot& a_snapshot)
    {
        fat_ = clampScore(a_snapshot.fat);
        muscle_ = clampScore(a_snapshot.muscle);
        lastUpdateGameHours_ = a_snapshot.lastUpdateGameHours;
        lastTrainingGameHours_ = (std::max)(0.0, a_snapshot.lastTrainingGameHours);
        dailyTrainingPoints_ = (std::max)(0.0f, a_snapshot.dailyTrainingPoints);
        dailyTrainingDay_ = a_snapshot.dailyTrainingDay;
        baselineWeight_ = a_snapshot.baselineWeight;
        lastFaceDelta_ = a_snapshot.lastFaceDelta;
        extendedFaceDelta_ = a_snapshot.extendedFaceDelta;
        initialized_ = a_snapshot.initialized;
    }

    void State::Clamp()
    {
        fat_ = clampScore(fat_);
        muscle_ = clampScore(muscle_);
    }
}
