#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <string>

namespace DP
{
    struct StateSnapshot
    {
        float                     fat{ 0.0f };
        float                     muscle{ 0.0f };
        double                    lastUpdateGameHours{ 0.0 };
        double                    lastTrainingGameHours{ 0.0 };
        float                     dailyTrainingPoints{ 0.0f };
        int                       dailyTrainingDay{ -1 };
        float                     baselineWeight{ 0.0f };
        float                     pendingFat{ 0.0f };
        float                     pendingFatHoursLeft{ 0.0f };
        float                     pendingMuscle{ 0.0f };
        std::array<float, 19>     lastFaceDelta{};
        std::map<std::string, float> extendedFaceDelta;
        std::uint32_t             version{ 1 };
        bool                      initialized{ false };
    };

    class State
    {
    public:
        static State& Get();

        void Reset();

        // Adds food points and applies pending decay. a_excessPoints
        // (points above current hunger) are what increase fat;
        // a_totalPoints provides the small muscle/protein fraction.
        // a_allowFatLoss only allows reducing fat when hungry/starving.
        // Base 0 leaves morphs untouched; the range is [0, 1].
        void AddFood(float a_totalPoints, float a_excessPoints, double a_gameHours, bool a_allowFatLoss = true);

        // Adds training points, burns fat (if a_allowFatLoss) and updates the
        // last activity timestamp. Respects the daily cap.
        void AddTraining(float a_points, double a_gameHours, bool a_allowFatLoss = true);

        // Applies the passage of game time. Idempotent if there are no new
        // hours since the last call. Fat only decreases if a_allowFatLoss.
        // Also gradually releases pending food fat.
        void ApplyDecay(double a_gameHours, bool a_allowFatLoss = true);

        // Applies the passage of time and converts accumulated training and
        // protein gain into muscle. Called when waking from sleep.
        void ApplySleep(double a_gameHours, bool a_allowFatLoss = true);

        void SetScores(float a_fat, float a_muscle);
        void SetBaselineWeight(float a_weight);

        [[nodiscard]] float Fat() const { return fat_; }
        [[nodiscard]] float Muscle() const { return muscle_; }
        [[nodiscard]] double LastUpdateGameHours() const { return lastUpdateGameHours_; }
        [[nodiscard]] double LastTrainingGameHours() const { return lastTrainingGameHours_; }
        [[nodiscard]] float DailyTrainingPoints() const { return dailyTrainingPoints_; }
        [[nodiscard]] int DailyTrainingDay() const { return dailyTrainingDay_; }
        [[nodiscard]] float BaselineWeight() const { return baselineWeight_; }
        [[nodiscard]] float PendingFat() const { return pendingFat_; }
        [[nodiscard]] float PendingFatHoursLeft() const { return pendingFatHoursLeft_; }
        [[nodiscard]] float PendingMuscle() const { return pendingMuscle_; }
        [[nodiscard]] float EstimatedPendingFatGain() const;
        [[nodiscard]] float EstimatedPendingMuscleGain() const;
        [[nodiscard]] bool Initialized() const { return initialized_; }

        void SetFaceDelta(std::size_t a_index, float a_delta);
        [[nodiscard]] float FaceDelta(std::size_t a_index) const;

        void SetExtendedFaceDelta(const std::string& a_name, float a_delta);
        [[nodiscard]] float ExtendedFaceDelta(const std::string& a_name) const;
        [[nodiscard]] const std::map<std::string, float>& ExtendedFaceDeltas() const { return extendedFaceDelta_; }

        [[nodiscard]] StateSnapshot Save() const;
        void Restore(const StateSnapshot& a_snapshot);

    private:
        void Clamp();
        void AddPendingFat(float a_rawGain);
        void ReleasePendingFat(double a_elapsedHours);

        float                 fat_{ 0.0f };
        float                 muscle_{ 0.0f };
        double                lastUpdateGameHours_{ -1.0 };
        double                lastTrainingGameHours_{ 0.0 };
        float                 dailyTrainingPoints_{ 0.0f };
        int                   dailyTrainingDay_{ -1 };
        float                 baselineWeight_{ 0.0f };
        float                 pendingFat_{ 0.0f };
        float                 pendingFatHoursLeft_{ 0.0f };
        float                 pendingMuscle_{ 0.0f };
        bool                  initialized_{ false };
        std::array<float, 19> lastFaceDelta_{};
        std::map<std::string, float> extendedFaceDelta_;
    };
}
