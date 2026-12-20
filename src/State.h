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

        // Suma puntos de comida y aplica el decay pendiente. a_excessPoints
        // (puntos por encima del hambre de SunHelm) es lo que sube la grasa;
        // a_totalPoints aporta la pequeña fracción de músculo/proteína.
        // a_allowFatLoss solo permite reducir grasa si hay hambre/famélico.
        // Base 0 sin cambios de morphs; el rango es [0, 1].
        void AddFood(float a_totalPoints, float a_excessPoints, double a_gameHours, bool a_allowFatLoss = true);

        // Suma puntos de entrenamiento, quema grasa (si a_allowFatLoss) y
        // actualiza la marca de última actividad. Respeta el límite diario.
        void AddTraining(float a_points, double a_gameHours, bool a_allowFatLoss = true);

        // Aplica el paso del tiempo de juego. Es idempotente si no hay horas
        // nuevas desde la última llamada. La grasa solo baja si a_allowFatLoss.
        void ApplyDecay(double a_gameHours, bool a_allowFatLoss = true);

        void SetScores(float a_fat, float a_muscle);
        void SetBaselineWeight(float a_weight);

        [[nodiscard]] float Fat() const { return fat_; }
        [[nodiscard]] float Muscle() const { return muscle_; }
        [[nodiscard]] double LastUpdateGameHours() const { return lastUpdateGameHours_; }
        [[nodiscard]] double LastTrainingGameHours() const { return lastTrainingGameHours_; }
        [[nodiscard]] float DailyTrainingPoints() const { return dailyTrainingPoints_; }
        [[nodiscard]] int DailyTrainingDay() const { return dailyTrainingDay_; }
        [[nodiscard]] float BaselineWeight() const { return baselineWeight_; }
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

        float                 fat_{ 0.0f };
        float                 muscle_{ 0.0f };
        double                lastUpdateGameHours_{ -1.0 };
        double                lastTrainingGameHours_{ 0.0 };
        float                 dailyTrainingPoints_{ 0.0f };
        int                   dailyTrainingDay_{ -1 };
        float                 baselineWeight_{ 0.0f };
        bool                  initialized_{ false };
        std::array<float, 19> lastFaceDelta_{};
        std::map<std::string, float> extendedFaceDelta_;
    };
}
