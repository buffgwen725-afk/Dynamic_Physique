#include "Serialization.h"

#include "BodyMorphs.h"
#include "FaceMorphs.h"
#include "State.h"
#include "Tick.h"

#include <SKSE/Interfaces.h>
#include <SKSE/Logger.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    constexpr std::uint32_t kPluginUID = 0x44504859;  // DPHY
    constexpr std::uint32_t kRecordType = 0x44504831; // DPH1
    constexpr std::uint32_t kRecordVersion = 1;

#pragma pack(push, 1)
    struct PersistedState
    {
        std::uint32_t version{ kRecordVersion };
        float         fat{ 0.0f };
        float         muscle{ 0.0f };
        double        lastUpdateGameHours{ 0.0 };
        double        lastTrainingGameHours{ 0.0 };
        float         dailyTrainingPoints{ 0.0f };
        std::int32_t  dailyTrainingDay{ -1 };
        float         baselineWeight{ 0.0f };
        float         faceDelta[19]{};
        std::uint8_t  initialized{ 0 };
        std::uint8_t  padding[3]{};
    };
#pragma pack(pop)

    static_assert(sizeof(PersistedState) == 120);

    void saveCallback(SKSE::SerializationInterface* a_interface)
    {
        if (!a_interface) {
            return;
        }

        const auto snapshot = DP::State::Get().Save();
        PersistedState persisted;
        persisted.version = kRecordVersion;
        persisted.fat = snapshot.fat;
        persisted.muscle = snapshot.muscle;
        persisted.lastUpdateGameHours = snapshot.lastUpdateGameHours;
        persisted.lastTrainingGameHours = snapshot.lastTrainingGameHours;
        persisted.dailyTrainingPoints = snapshot.dailyTrainingPoints;
        persisted.dailyTrainingDay = snapshot.dailyTrainingDay;
        persisted.baselineWeight = snapshot.baselineWeight;
        persisted.initialized = snapshot.initialized ? 1 : 0;
        std::memcpy(persisted.faceDelta, snapshot.lastFaceDelta.data(), sizeof(persisted.faceDelta));

        if (!a_interface->OpenRecord(kRecordType, kRecordVersion)) {
            SKSE::log::error("Serialization: no se pudo abrir el registro de guardado");
            return;
        }

        if (!a_interface->WriteRecordData(persisted)) {
            SKSE::log::error("Serialization: no se pudo escribir el estado");
            return;
        }

        // Deltas de morphs extendidos de RaceMenu (RANs/CME/NSK/EFM), por nombre.
        const auto extendedCount = static_cast<std::uint32_t>(snapshot.extendedFaceDelta.size());
        a_interface->WriteRecordData(extendedCount);
        for (const auto& [name, delta] : snapshot.extendedFaceDelta) {
            if (name.empty() || name.size() > 0xFFFF) {
                continue;
            }
            const auto nameLength = static_cast<std::uint16_t>(name.size());
            a_interface->WriteRecordData(nameLength);
            a_interface->WriteRecordData(name.data(), static_cast<std::uint32_t>(nameLength));
            a_interface->WriteRecordData(delta);
        }

        SKSE::log::info("Serialization: estado guardado (fat={:.3f}, muscle={:.3f}, faceExtra={})",
            snapshot.fat, snapshot.muscle, extendedCount);
    }

    void loadCallback(SKSE::SerializationInterface* a_interface)
    {
        if (!a_interface) {
            return;
        }

        std::uint32_t type{ 0 };
        std::uint32_t version{ 0 };
        std::uint32_t length{ 0 };

        while (a_interface->GetNextRecordInfo(type, version, length)) {
            if (type != kRecordType) {
                continue;
            }

            // Leer el tamano declarado permite que futuras versiones anadan
            // campos sin romper la carga de registros antiguos.
            constexpr std::uint32_t kMaxRecordBytes = 4096;
            if (length < sizeof(PersistedState) || length > kMaxRecordBytes) {
                SKSE::log::error("Serialization: tamaño de registro inesperado ({})", length);
                continue;
            }

            std::vector<std::uint8_t> buffer(length);
            const auto read = a_interface->ReadRecordData(buffer.data(), length);
            if (read < sizeof(PersistedState)) {
                SKSE::log::error("Serialization: lectura incompleta ({} de {} bytes)",
                    read, length);
                continue;
            }
            if (read != length) {
                SKSE::log::warn("Serialization: registro parcial ({} de {} bytes)", read, length);
            }

            PersistedState persisted{};
            std::memcpy(&persisted, buffer.data(), sizeof(persisted));
            if (persisted.version != kRecordVersion) {
                SKSE::log::warn("Serialization: versión {} no soportada", persisted.version);
                continue;
            }

            DP::StateSnapshot snapshot;
            snapshot.fat = persisted.fat;
            snapshot.muscle = persisted.muscle;
            snapshot.lastUpdateGameHours = persisted.lastUpdateGameHours;
            snapshot.lastTrainingGameHours = persisted.lastTrainingGameHours;
            snapshot.dailyTrainingPoints = persisted.dailyTrainingPoints;
            snapshot.dailyTrainingDay = persisted.dailyTrainingDay;
            snapshot.baselineWeight = persisted.baselineWeight;
            snapshot.initialized = persisted.initialized != 0;
            std::memcpy(snapshot.lastFaceDelta.data(), persisted.faceDelta, sizeof(persisted.faceDelta));

            // Bloque opcional de deltas de cara extendidos (registros antiguos no lo tienen).
            std::size_t offset = sizeof(PersistedState);
            if (buffer.size() >= offset + sizeof(std::uint32_t)) {
                std::uint32_t extendedCount{ 0 };
                std::memcpy(&extendedCount, buffer.data() + offset, sizeof(extendedCount));
                offset += sizeof(extendedCount);
                for (std::uint32_t i = 0; i < extendedCount; ++i) {
                    if (offset + sizeof(std::uint16_t) > buffer.size()) {
                        break;
                    }
                    std::uint16_t nameLength{ 0 };
                    std::memcpy(&nameLength, buffer.data() + offset, sizeof(nameLength));
                    offset += sizeof(nameLength);
                    if (offset + nameLength + sizeof(float) > buffer.size()) {
                        break;
                    }
                    std::string name(reinterpret_cast<const char*>(buffer.data() + offset), nameLength);
                    offset += nameLength;
                    float delta{ 0.0f };
                    std::memcpy(&delta, buffer.data() + offset, sizeof(delta));
                    offset += sizeof(delta);
                    if (!name.empty()) {
                        snapshot.extendedFaceDelta.emplace(std::move(name), delta);
                    }
                }
            }

            DP::State::Get().Restore(snapshot);
            DP::BodyMorphs::ResetCache();
            DP::FaceMorphs::ResetCache();
            DP::Tick::OnLoadGame();

            SKSE::log::info("Serialization: estado cargado (fat={:.3f}, muscle={:.3f}, faceExtra={})",
                snapshot.fat, snapshot.muscle, snapshot.extendedFaceDelta.size());
        }
    }

    void revertCallback(SKSE::SerializationInterface* a_interface)
    {
        (void)a_interface;
        DP::State::Get().Reset();
        DP::BodyMorphs::ResetCache();
        DP::FaceMorphs::ResetCache();
        DP::Tick::OnLoadGame();
        SKSE::log::info("Serialization: estado revertido (nueva partida/menú)");
    }
}

namespace DP::Serialization
{
    bool Register()
    {
        auto* serialization = SKSE::GetSerializationInterface();
        if (!serialization) {
            SKSE::log::error("Serialization: interfaz de serialización no disponible");
            return false;
        }

        serialization->SetUniqueID(kPluginUID);
        serialization->SetSaveCallback(saveCallback);
        serialization->SetLoadCallback(loadCallback);
        serialization->SetRevertCallback(revertCallback);

        SKSE::log::info("Serialization: co-save registrado");
        return true;
    }
}
