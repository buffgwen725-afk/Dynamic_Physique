#include "Serialization.h"

#include "BodyMorphs.h"
#include "FaceMorphs.h"
#include "NpcMorphs.h"
#include "State.h"
#include "Tick.h"

#include <SKSE/Interfaces.h>
#include <SKSE/Logger.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

namespace
{
    constexpr std::uint32_t kPluginUID = 0x44504859;  // DPHY
    constexpr std::uint32_t kRecordType = 0x44504831; // DPH1
    constexpr std::uint32_t kRecordVersion = 3;
    constexpr std::uint32_t kMinRecordVersion = 1;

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
            SKSE::log::error("Serialization: could not open save record");
            return;
        }

        if (!a_interface->WriteRecordData(persisted)) {
            SKSE::log::error("Serialization: could not write state");
            return;
        }

        // RaceMenu extended morph deltas (RANs/CME/NSK/EFM), by name.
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

        // Pending progress block (version 2): digesting fat and muscle
        // waiting to be applied on sleep.
        const std::array<float, 3> pending{
            snapshot.pendingFat,
            snapshot.pendingFatHoursLeft,
            snapshot.pendingMuscle
        };
        a_interface->WriteRecordData(pending.data(), static_cast<std::uint32_t>(pending.size() * sizeof(float)));

        // NPC roll table (version 3): one fixed fat/muscle pair per humanoid
        // NPC base FormID.
        const auto npcRolls = DP::NpcMorphs::SnapshotRolls();
        const auto npcCount = static_cast<std::uint32_t>(npcRolls.size());
        a_interface->WriteRecordData(npcCount);
        for (const auto& [baseID, roll] : npcRolls) {
            a_interface->WriteRecordData(baseID);
            a_interface->WriteRecordData(roll.fat);
            a_interface->WriteRecordData(roll.muscle);
        }

        SKSE::log::info(
            "Serialization: state saved (fat={:.3f}, muscle={:.3f}, pendingFat={:.4f}, pendingMuscle={:.4f}, faceExtra={}, npcRolls={})",
            snapshot.fat, snapshot.muscle, snapshot.pendingFat, snapshot.pendingMuscle,
            extendedCount, npcCount);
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

            // Reading the declared size lets future versions add fields
            // without breaking loading of older records.
            constexpr std::uint32_t kMaxRecordBytes = 8 * 1024 * 1024;
            if (length < sizeof(PersistedState) || length > kMaxRecordBytes) {
                SKSE::log::error("Serialization: unexpected record size ({})", length);
                continue;
            }

            std::vector<std::uint8_t> buffer(length);
            const auto read = a_interface->ReadRecordData(buffer.data(), length);
            if (read < sizeof(PersistedState)) {
                SKSE::log::error("Serialization: incomplete read ({} of {} bytes)",
                    read, length);
                continue;
            }
            if (read != length) {
                SKSE::log::warn("Serialization: partial record ({} of {} bytes)", read, length);
            }

            PersistedState persisted{};
            std::memcpy(&persisted, buffer.data(), sizeof(persisted));
            if (persisted.version < kMinRecordVersion || persisted.version > kRecordVersion) {
                SKSE::log::warn("Serialization: version {} not supported", persisted.version);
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

            // Optional extended face delta block (older records do not have it).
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

            // Optional pending progress block (version 2+ records).
            if (persisted.version >= 2 && buffer.size() >= offset + 3 * sizeof(float)) {
                std::array<float, 3> pending{};
                std::memcpy(pending.data(), buffer.data() + offset, pending.size() * sizeof(float));
                offset += pending.size() * sizeof(float);
                snapshot.pendingFat = pending[0];
                snapshot.pendingFatHoursLeft = pending[1];
                snapshot.pendingMuscle = pending[2];
            }

            // Optional NPC roll block (version 3+ records).
            DP::NpcMorphs::RollMap npcRolls;
            if (persisted.version >= 3 && buffer.size() >= offset + sizeof(std::uint32_t)) {
                std::uint32_t npcCount{ 0 };
                std::memcpy(&npcCount, buffer.data() + offset, sizeof(npcCount));
                offset += sizeof(npcCount);

                constexpr std::size_t kNpcEntryBytes =
                    sizeof(std::uint32_t) + 2 * sizeof(float);
                const auto availableEntries =
                    (buffer.size() > offset ? buffer.size() - offset : 0) / kNpcEntryBytes;
                if (npcCount > availableEntries) {
                    SKSE::log::warn(
                        "Serialization: NPC roll block declares {} entries but only {} fit; reading what is available",
                        npcCount, availableEntries);
                    npcCount = static_cast<std::uint32_t>(availableEntries);
                }

                for (std::uint32_t i = 0; i < npcCount; ++i) {
                    std::uint32_t storedID{ 0 };
                    float fat{ 0.0f };
                    float muscle{ 0.0f };
                    std::memcpy(&storedID, buffer.data() + offset, sizeof(storedID));
                    offset += sizeof(storedID);
                    std::memcpy(&fat, buffer.data() + offset, sizeof(fat));
                    offset += sizeof(fat);
                    std::memcpy(&muscle, buffer.data() + offset, sizeof(muscle));
                    offset += sizeof(muscle);

                    RE::FormID resolvedID = storedID;
                    RE::FormID mappedID = 0;
                    if (a_interface->ResolveFormID(storedID, mappedID)) {
                        resolvedID = mappedID;
                    } else {
                        continue;
                    }
                    npcRolls.emplace(
                        static_cast<std::uint32_t>(resolvedID),
                        DP::NpcMorphs::Roll{ fat, muscle });
                }
            }

            DP::State::Get().Restore(snapshot);
            DP::NpcMorphs::RestoreRolls(npcRolls);
            DP::BodyMorphs::ResetCache();
            DP::FaceMorphs::ResetCache();
            DP::Tick::OnLoadGame();

            SKSE::log::info(
                "Serialization: state loaded (fat={:.3f}, muscle={:.3f}, pendingFat={:.4f}, pendingMuscle={:.4f}, faceExtra={}, npcRolls={})",
                snapshot.fat, snapshot.muscle, snapshot.pendingFat, snapshot.pendingMuscle,
                snapshot.extendedFaceDelta.size(), npcRolls.size());
        }
    }

    void revertCallback(SKSE::SerializationInterface* a_interface)
    {
        (void)a_interface;
        DP::State::Get().Reset();
        DP::NpcMorphs::Reset();
        DP::BodyMorphs::ResetCache();
        DP::FaceMorphs::ResetCache();
        DP::Tick::OnLoadGame();
        SKSE::log::info("Serialization: state reverted (new game/menu)");
    }
}

namespace DP::Serialization
{
    bool Register()
    {
        auto* serialization = SKSE::GetSerializationInterface();
        if (!serialization) {
            SKSE::log::error("Serialization: serialization interface unavailable");
            return false;
        }

        serialization->SetUniqueID(kPluginUID);
        serialization->SetSaveCallback(saveCallback);
        serialization->SetLoadCallback(loadCallback);
        serialization->SetRevertCallback(revertCallback);

        SKSE::log::info("Serialization: co-save registered");
        return true;
    }
}
