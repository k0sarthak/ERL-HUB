#pragma once
// Records.h - fixed-layout (trivially copyable) structs used ONLY for binary files.
// FROZEN INTERFACE. Classes convert to/from these explicitly (toRecord / fromRecord);
// objects containing std::string, pointers or vectors are NEVER written directly.
// Always value-initialise before filling:  CargoRecord r{};  (zeroes padding bytes).
#include <cstdint>
#include <type_traits>
#include "Common.h"

namespace ReliefOps {

struct FileHeader {              // first bytes of every .dat file
    char          magic[4];      // identifies the file kind
    std::uint32_t version;       // format version (currently 1)
    std::uint32_t count;         // number of records that follow
};

struct CargoRecord {             // one supply line inside one depot
    std::int32_t depotId, cargoId, quantity, category, priority, reserved;
    char         name[NAME_LEN];
    double       unitWeightKg;
};

struct DepotRecord {
    std::int32_t depotId, reserved;
    char         location[NAME_LEN];
    double       x, y;
};

struct VehicleRecord {
    std::int32_t vehicleId, type, status, assignedMissionId, homeDepotId;
    std::int32_t terrainRating;  // ground: max corridor damage passable
    std::int32_t landTolerance;  // amphibious: max corridor damage tolerated on land
    std::int32_t medicalBeds;
    char         name[NAME_LEN];
    double       capacityTonnes, fuelCapacity, fuelLevel, fuelBurnPerKm, cruiseSpeedKmh, rangeKm, posX, posY;
};

struct SupplyLineRecord { std::int32_t cargoId, quantity; };

struct MissionRecord {
    std::int32_t missionId, category, priority, status, assignedVehicleId;
    std::int32_t corridorDamage, waterAccessible, supplyCount;
    char         location[NAME_LEN];
    double       x, y, requiredCapacityTonnes;
    SupplyLineRecord supplies[MAX_LINES];
};

struct ManifestLineRecord { std::int32_t cargoId, quantity; double unitWeightKg; };

struct DispatchLogRecord {
    std::int32_t dispatchId, missionId, vehicleId, depotId, manifestId, lineCount, reserved0, reserved1;
    std::int64_t timestamp;
    double       tonnes;
    ManifestLineRecord lines[MAX_LINES];
};

static_assert(std::is_trivially_copyable<FileHeader>::value, "binary record must be trivially copyable");
static_assert(std::is_trivially_copyable<CargoRecord>::value, "binary record must be trivially copyable");
static_assert(std::is_trivially_copyable<DepotRecord>::value, "binary record must be trivially copyable");
static_assert(std::is_trivially_copyable<VehicleRecord>::value, "binary record must be trivially copyable");
static_assert(std::is_trivially_copyable<MissionRecord>::value, "binary record must be trivially copyable");
static_assert(std::is_trivially_copyable<DispatchLogRecord>::value, "binary record must be trivially copyable");

}  // namespace ReliefOps
