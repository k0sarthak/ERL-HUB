#pragma once
// DistributionDepot.h - regional depot: stock, registered vehicles, dispatch history.  [Owner: Sarthak]
// Depends only on ReliefCargo + DispatchRecord. Vehicles are stored by ID, so there is NO dependency
// on the vehicle hierarchy (keeps the two developers' modules decoupled).
#include <iosfwd>
#include <string>
#include <unordered_map>
#include <vector>
#include "Common.h"
#include "DispatchRecord.h"
#include "Exceptions.h"
#include "ReliefCargo.h"
#include "Records.h"

namespace ReliefOps::Logistics { class IncidentCommander; }

namespace ReliefOps::Inventory {

// State captured before a dispatch so a failed dispatch can be undone completely.
struct DepotSnapshot {
    std::unordered_map<int, ReliefCargo> stock;
    std::size_t dispatchCount = 0;
};

class DistributionDepot {
public:
    DistributionDepot() = default;
    DistributionDepot(int id, std::string location, Coordinates coords);

    int id() const { return id_; }
    const std::string& location() const { return location_; }
    Coordinates coordinates() const { return coords_; }

    // --- inventory --------------------------------------------------------
    void addCargo(const ReliefCargo& cargo);                 // new supply type; duplicate ID -> InvalidOperationException
    bool hasCargo(int cargoId) const;
    int stockOf(int cargoId) const;                          // 0 if unknown
    bool hasStock(int cargoId, int units) const;             // insufficient-stock check (no mutation)
    const ReliefCargo& cargo(int cargoId) const;             // throws InvalidOperationException if unknown
    ReliefCargo& cargoRef(int cargoId);                      // UNIT I: return by reference (update in place)
    std::vector<ReliefCargo> inventory() const;              // sorted by cargo ID (std::sort)
    double totalStockTonnes() const;

    DistributionDepot& operator+=(const ReliefCargo& incoming);   // RESTOCK: merges quantity (adds the item if new)
    DistributionDepot& operator-=(const ReliefCargo& outgoing);   // DEDUCT on departure: throws InsufficientStockException

    void printInventory(std::ostream& os) const;             // tabular report using Fmt manipulators

    // --- registered vehicles (by ID) -------------------------------------
    void registerVehicle(int vehicleId);                     // ignores duplicates
    void unregisterVehicle(int vehicleId);
    bool hasVehicle(int vehicleId) const;
    const std::vector<int>& vehicleIds() const { return vehicleIds_; }

    // --- dispatch history ----------------------------------------------------
    void recordDispatch(const Logistics::DispatchRecord& record);       // copies record (manifest deep-copied)
    const std::vector<Logistics::DispatchRecord>& dispatchRecords() const { return dispatchRecords_; }

    // --- transaction support -------------------------------------------------
    DepotSnapshot snapshot() const;
    void restore(const DepotSnapshot& snap);                 // restores stock and trims records added after the snapshot

    // --- explicit binary serialisation ---------------------------------------
    DepotRecord toRecord() const;
    static DistributionDepot fromRecord(const DepotRecord& rec);
    std::vector<CargoRecord> toCargoRecords() const;
    void loadCargoRecords(const std::vector<CargoRecord>& records);   // takes only records whose depotId matches

    friend class Logistics::IncidentCommander;               // UNIT I: friend class

private:
    int id_ = 0;
    std::string location_;
    Coordinates coords_;
    std::unordered_map<int, ReliefCargo> stock_;
    std::vector<int> vehicleIds_;
    std::vector<Logistics::DispatchRecord> dispatchRecords_;
};

// UNIT I - function overloading: two allocation strategies, both take the depot BY REFERENCE.
struct AllocationResult { int cargoId = 0; int units = 0; double tonnes = 0.0; };

// (1) Volume-based: allocates as many whole units as fit inside payloadTonnes (bounded by stock).
AllocationResult allocateSupplies(DistributionDepot& depot, int cargoId, double payloadTonnes);
// (2) Priority-based medical triage: allocates exactly `units` of a MEDICAL item; Critical/High urgency only.
AllocationResult allocateSupplies(DistributionDepot& depot, int cargoId, int units, Priority urgency);

}  // namespace ReliefOps::Inventory
