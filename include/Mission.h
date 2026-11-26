#pragma once
// Mission.h - emergency mission, comparators and reference-based helpers.  [Owner: Sarthak]
#include <string>
#include <vector>
#include "Common.h"
#include "Exceptions.h"
#include "Records.h"

namespace ReliefOps::Logistics {

class IncidentCommander;   // forward declaration only

struct SupplyRequirement { int cargoId = 0; int quantity = 0; };

class Mission {
public:
    Mission() = default;
    Mission(int id, std::string location, Coordinates where, EmergencyCategory category,
            Priority priority, double requiredCapacityTonnes,
            int corridorDamage = 0 /*0 clear .. 5 destroyed*/, bool waterAccessible = false);

    int id() const { return id_; }
    const std::string& location() const { return location_; }
    Coordinates coordinates() const { return where_; }
    EmergencyCategory category() const { return category_; }
    Priority priority() const { return priority_; }
    double requiredCapacityTonnes() const { return requiredCapacityTonnes_; }
    int corridorDamage() const { return corridorDamage_; }
    bool waterAccessible() const { return waterAccessible_; }
    MissionStatus status() const { return status_; }
    int assignedVehicleId() const { return assignedVehicleId_; }
    bool isPending() const { return status_ == MissionStatus::Pending; }

    // UNIT I - return by reference: callers read / update the supply list in place.
    std::vector<SupplyRequirement>& supplies() { return supplies_; }
    const std::vector<SupplyRequirement>& supplies() const { return supplies_; }
    void addSupply(int cargoId, int quantity);            // merges duplicates; max MAX_LINES lines

    // Normal (rule-enforcing) mutators. IncidentCommander can bypass these.
    void setStatus(MissionStatus next);                   // enforces legal transitions, else InvalidOperationException
    void setPriority(Priority p);                         // only while Pending
    void setRequiredCapacity(double tonnes);              // only while Pending, must be > 0
    void assignVehicle(int vehicleId);
    void clearAssignment();

    MissionRecord toRecord() const;
    static Mission fromRecord(const MissionRecord& rec);

    friend class IncidentCommander;                       // UNIT I: friend class (emergency overrides)

private:
    int id_ = 0;
    std::string location_;
    Coordinates where_;
    EmergencyCategory category_ = EmergencyCategory::Rescue;
    Priority priority_ = Priority::Medium;
    double requiredCapacityTonnes_ = 0.0;
    int corridorDamage_ = 0;
    bool waterAccessible_ = false;
    MissionStatus status_ = MissionStatus::Pending;
    int assignedVehicleId_ = 0;
    std::vector<SupplyRequirement> supplies_;
};

// UNIT I - call by reference: modifies the caller's mission directly, no copy.
void adjustMission(Mission& mission, Priority newPriority, double newCapacityTonnes);
// UNIT I - return by reference: returns the element inside the vector (throws InvalidOperationException if absent).
Mission& findMission(std::vector<Mission>& missions, int id);
const Mission& findMission(const std::vector<Mission>& missions, int id);

// UNIT IV - functors.
// Dispatch order: most urgent first (Critical=1 ... Low=4), ties broken by lower mission ID.
struct MissionPriorityComparator {
    bool operator()(const Mission& a, const Mission& b) const;
};
// Triage order: medical missions first, then by priority, then mission ID ("sorting urgent medical needs").
struct MedicalTriageComparator {
    bool operator()(const Mission& a, const Mission& b) const;
};

}  // namespace ReliefOps::Logistics
