// Mission.cpp - mission rules, reference-based helpers and comparator functors.  [Sarthak]
#include "Mission.h"
#include <utility>

namespace ReliefOps::Logistics {

Mission::Mission(int id, std::string location, Coordinates where, EmergencyCategory category,
                 Priority priority, double requiredCapacityTonnes, int corridorDamage, bool waterAccessible)
    : id_(id), location_(std::move(location)), where_(where), category_(category), priority_(priority),
      requiredCapacityTonnes_(requiredCapacityTonnes), corridorDamage_(corridorDamage), waterAccessible_(waterAccessible) {
    if (id_ <= 0) throw InvalidOperationException("Mission ID must be positive");
    if (location_.empty()) throw InvalidOperationException("Mission needs a disaster location");
    if (requiredCapacityTonnes_ < 0.0) throw InvalidOperationException("Required capacity cannot be negative");
    if (corridorDamage_ < 0 || corridorDamage_ > 5) throw InvalidOperationException("Corridor damage must be 0-5");
}

void Mission::addSupply(int cargoId, int quantity) {
    if (cargoId <= 0 || quantity <= 0) throw InvalidOperationException("Supply line needs positive cargo ID and quantity");
    for (SupplyRequirement& s : supplies_) {
        if (s.cargoId == cargoId) { s.quantity += quantity; return; }
    }
    if (supplies_.size() >= MAX_LINES) throw InvalidOperationException("A mission can list at most 8 supply lines");
    supplies_.push_back(SupplyRequirement{cargoId, quantity});
}

// Legal life-cycle: Pending -> Assigned -> InTransit -> Completed ; any non-final state -> Failed.
void Mission::setStatus(MissionStatus next) {
    if (next == status_) return;
    bool legal = false;
    switch (status_) {
        case MissionStatus::Pending:   legal = (next == MissionStatus::Assigned || next == MissionStatus::Failed); break;
        case MissionStatus::Assigned:  legal = (next == MissionStatus::InTransit || next == MissionStatus::Failed); break;
        case MissionStatus::InTransit: legal = (next == MissionStatus::Completed || next == MissionStatus::Failed); break;
        case MissionStatus::Completed:
        case MissionStatus::Failed:    legal = false; break;
    }
    if (!legal)
        throw InvalidOperationException(std::string("Illegal mission status change ") + toString(status_) + " -> " + toString(next));
    status_ = next;
}

void Mission::setPriority(Priority p) {
    if (!isPending()) throw InvalidOperationException("Priority can only be changed while the mission is Pending");
    priority_ = p;
}

void Mission::setRequiredCapacity(double tonnes) {
    if (!isPending()) throw InvalidOperationException("Capacity can only be changed while the mission is Pending");
    if (tonnes <= 0.0) throw InvalidOperationException("Required capacity must be positive");
    requiredCapacityTonnes_ = tonnes;
}

void Mission::assignVehicle(int vehicleId) {
    if (vehicleId <= 0) throw InvalidOperationException("Invalid vehicle ID");
    setStatus(MissionStatus::Assigned);      // validates Pending -> Assigned first
    assignedVehicleId_ = vehicleId;
}

void Mission::clearAssignment() { assignedVehicleId_ = 0; }

MissionRecord Mission::toRecord() const {
    MissionRecord r{};
    r.missionId = id_;
    r.category = static_cast<int>(category_);
    r.priority = static_cast<int>(priority_);
    r.status = static_cast<int>(status_);
    r.assignedVehicleId = assignedVehicleId_;
    r.corridorDamage = corridorDamage_;
    r.waterAccessible = waterAccessible_ ? 1 : 0;
    r.supplyCount = static_cast<int>(supplies_.size());
    copyToField(r.location, NAME_LEN, location_);
    r.x = where_.x;
    r.y = where_.y;
    r.requiredCapacityTonnes = requiredCapacityTonnes_;
    for (std::size_t i = 0; i < supplies_.size() && i < MAX_LINES; ++i) {
        r.supplies[i].cargoId = supplies_[i].cargoId;
        r.supplies[i].quantity = supplies_[i].quantity;
    }
    return r;
}

Mission Mission::fromRecord(const MissionRecord& rec) {
    if (rec.supplyCount < 0 || static_cast<std::size_t>(rec.supplyCount) > MAX_LINES)
        throw InvalidOperationException("Corrupt mission record (supply count)");
    Mission m(rec.missionId, fromField(rec.location, NAME_LEN), Coordinates{rec.x, rec.y},
              static_cast<EmergencyCategory>(rec.category), static_cast<Priority>(rec.priority),
              rec.requiredCapacityTonnes, rec.corridorDamage, rec.waterAccessible != 0);
    m.status_ = static_cast<MissionStatus>(rec.status);          // restore saved state directly (class-private access)
    m.assignedVehicleId_ = rec.assignedVehicleId;
    for (int i = 0; i < rec.supplyCount; ++i) m.addSupply(rec.supplies[i].cargoId, rec.supplies[i].quantity);
    return m;
}

// UNIT I - call by reference: the caller's Mission is modified in place. Validate first so a failure changes nothing.
void adjustMission(Mission& mission, Priority newPriority, double newCapacityTonnes) {
    if (!mission.isPending()) throw InvalidOperationException("Only Pending missions can be adjusted");
    if (newCapacityTonnes <= 0.0) throw InvalidOperationException("Required capacity must be positive");
    mission.setPriority(newPriority);
    mission.setRequiredCapacity(newCapacityTonnes);
}

// UNIT I - return by reference: hands back the element that lives inside the caller's vector.
Mission& findMission(std::vector<Mission>& missions, int id) {
    for (Mission& m : missions) if (m.id() == id) return m;
    throw InvalidOperationException("Mission " + std::to_string(id) + " not found");
}
const Mission& findMission(const std::vector<Mission>& missions, int id) {
    for (const Mission& m : missions) if (m.id() == id) return m;
    throw InvalidOperationException("Mission " + std::to_string(id) + " not found");
}

// UNIT IV - functors.
bool MissionPriorityComparator::operator()(const Mission& a, const Mission& b) const {
    if (a.priority() != b.priority()) return static_cast<int>(a.priority()) < static_cast<int>(b.priority());
    return a.id() < b.id();
}

bool MedicalTriageComparator::operator()(const Mission& a, const Mission& b) const {
    bool aMed = a.category() == EmergencyCategory::Medical;
    bool bMed = b.category() == EmergencyCategory::Medical;
    if (aMed != bMed) return aMed;                                   // medical needs first
    return MissionPriorityComparator()(a, b);                        // then priority, then ID
}

}  // namespace ReliefOps::Logistics
