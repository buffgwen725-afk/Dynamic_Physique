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
        pendingFat_ = 0.0f;
        pendingFatHoursLeft_ = 0.0f;
        pendingMuscle_ = 0.0f;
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
            AddPendingFat(excessPoints * settings.fatGainPerPoint);
        }

        // Food protein accumulates and becomes muscle on sleep, just like
        // training gain.
        const auto proteinGain = a_totalPoints * settings.muscleGainPerFoodPoint;
        if (proteinGain > 0.0f) {
            pendingMuscle_ += proteinGain;
        }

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
            // Even if the daily cap blocks the gain, the player is still
            // training: inactivity decay must not start.
            lastTrainingGameHours_ = a_gameHours;
            return;
        }

        dailyTrainingPoints_ += allowed;
        lastTrainingGameHours_ = a_gameHours;

        // Training stimulus accumulates and is applied on sleep.
        const auto muscleGain = allowed * settings.muscleGainPerTrainingPoint;
        if (muscleGain > 0.0f) {
            pendingMuscle_ += muscleGain;
        }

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

        // Muscle only decays once the delay has elapsed, not from the start
        // of the interval. If already decaying, count from the last update.
        const auto muscleDecayDelayHours = settings.muscleDecayDelayDays * 24.0;
        const auto muscleDecayStart = (std::max)(lastUpdateGameHours_, lastTrainingGameHours_ + muscleDecayDelayHours);
        const auto muscleDecayHours = a_gameHours - muscleDecayStart;
        if (muscleDecayHours > 0.0) {
            muscle_ -= settings.muscleDecayPerDay * static_cast<float>(muscleDecayHours / 24.0);
        }

        ReleasePendingFat(elapsedHours);
        lastUpdateGameHours_ = a_gameHours;
        Clamp();
    }

    void State::ApplySleep(double a_gameHours, bool a_allowFatLoss)
    {
        ApplyDecay(a_gameHours, a_allowFatLoss);

        if (pendingMuscle_ > 0.0f) {
            const auto& settings = Config::Get().state;
            muscle_ += diminishing(pendingMuscle_, muscle_, settings.muscleGainCurve);
            pendingMuscle_ = 0.0f;
            Clamp();
        }
    }

    void State::AddPendingFat(float a_rawGain)
    {
        if (a_rawGain <= 0.0f) {
            return;
        }

        const auto& settings = Config::Get().state;
        const auto hours = settings.fatAbsorptionHours;
        if (hours <= 0.0f) {
            fat_ += diminishing(a_rawGain, fat_, settings.fatGainCurve);
            return;
        }

        if (pendingFat_ <= 0.0000001f || pendingFatHoursLeft_ <= 0.0000001f) {
            pendingFat_ = a_rawGain;
            pendingFatHoursLeft_ = hours;
            return;
        }

        // Multiple meals share one pool; remaining time is weighted by amount
        // so each meal is absorbed linearly.
        const auto weightedHours =
            (pendingFat_ * pendingFatHoursLeft_ + a_rawGain * hours) /
            (pendingFat_ + a_rawGain);
        pendingFat_ += a_rawGain;
        pendingFatHoursLeft_ = weightedHours;
    }

    void State::ReleasePendingFat(double a_elapsedHours)
    {
        if (pendingFat_ <= 0.0000001f || a_elapsedHours <= 0.0) {
            return;
        }

        const auto hoursLeft = (std::max)(pendingFatHoursLeft_, 0.0001f);
        const auto elapsed = static_cast<float>(a_elapsedHours);
        const auto fraction = elapsed >= hoursLeft ? 1.0f : elapsed / hoursLeft;
        const auto released = pendingFat_ * fraction;
        pendingFat_ -= released;
        pendingFatHoursLeft_ = (std::max)(0.0f, hoursLeft - elapsed);

        if (pendingFat_ <= 0.0000001f) {
            pendingFat_ = 0.0f;
            pendingFatHoursLeft_ = 0.0f;
        }

        if (released > 0.0f) {
            const auto& settings = Config::Get().state;
            fat_ += diminishing(released, fat_, settings.fatGainCurve);
        }
    }

    float State::EstimatedPendingFatGain() const
    {
        if (pendingFat_ <= 0.0f) {
            return 0.0f;
        }
        const auto& settings = Config::Get().state;
        return diminishing(pendingFat_, fat_, settings.fatGainCurve);
    }

    float State::EstimatedPendingMuscleGain() const
    {
        if (pendingMuscle_ <= 0.0f) {
            return 0.0f;
        }
        const auto& settings = Config::Get().state;
        return diminishing(pendingMuscle_, muscle_, settings.muscleGainCurve);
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
        snapshot.pendingFat = pendingFat_;
        snapshot.pendingFatHoursLeft = pendingFatHoursLeft_;
        snapshot.pendingMuscle = pendingMuscle_;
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
        pendingFat_ = (std::max)(0.0f, a_snapshot.pendingFat);
        pendingFatHoursLeft_ = (std::max)(0.0f, a_snapshot.pendingFatHoursLeft);
        pendingMuscle_ = (std::max)(0.0f, a_snapshot.pendingMuscle);
        lastFaceDelta_ = a_snapshot.lastFaceDelta;
        extendedFaceDelta_ = a_snapshot.extendedFaceDelta;
        initialized_ = a_snapshot.initialized;
    }

    void State::Clamp()
    {
        fat_ = clampScore(fat_);
        muscle_ = clampScore(muscle_);
        pendingFat_ = (std::max)(0.0f, pendingFat_);
        pendingFatHoursLeft_ = (std::max)(0.0f, pendingFatHoursLeft_);
        pendingMuscle_ = (std::max)(0.0f, pendingMuscle_);
    }
}
