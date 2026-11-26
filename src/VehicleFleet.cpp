// VehicleFleet.cpp - owns ReliefVehicle* base pointers; demonstrates dynamic dispatch and virtual destruction.  [Rishi]
#include "VehicleFleet.h"
#include <algorithm>
#include <iomanip>
#include <ostream>
#include "Manipulators.h"
#include "VehicleTypes.h"

namespace ReliefOps::Logistics {

// Deleting through the BASE pointer is correct only because ~ReliefVehicle() is virtual.
VehicleFleet::~VehicleFleet() { clear(); }

void VehicleFleet::clear() {
    for (ReliefVehicle* v : vehicles_) delete v;
    vehicles_.clear();
}

void VehicleFleet::add(std::unique_ptr<ReliefVehicle> vehicle) {
    if (!vehicle) throw InvalidOperationException("Cannot add a null vehicle");
    if (contains(vehicle->id())) throw InvalidOperationException("Vehicle ID " + std::to_string(vehicle->id()) + " already exists");
    vehicles_.push_back(vehicle.get());      // if push_back throws, the unique_ptr still frees the vehicle
    vehicle.release();                       // ownership now belongs to the fleet
}

bool VehicleFleet::contains(int vehicleId) const {
    return std::any_of(vehicles_.begin(), vehicles_.end(), [vehicleId](const ReliefVehicle* v) { return v->id() == vehicleId; });
}

ReliefVehicle& VehicleFleet::get(int vehicleId) {
    for (ReliefVehicle* v : vehicles_) if (v->id() == vehicleId) return *v;
    throw InvalidOperationException("Vehicle " + std::to_string(vehicleId) + " not found");
}
const ReliefVehicle& VehicleFleet::get(int vehicleId) const {
    for (const ReliefVehicle* v : vehicles_) if (v->id() == vehicleId) return *v;
    throw InvalidOperationException("Vehicle " + std::to_string(vehicleId) + " not found");
}

bool VehicleFleet::remove(int vehicleId) {
    auto it = std::find_if(vehicles_.begin(), vehicles_.end(), [vehicleId](const ReliefVehicle* v) { return v->id() == vehicleId; });
    if (it == vehicles_.end()) return false;
    delete *it;
    vehicles_.erase(it);
    return true;
}

std::vector<ReliefVehicle*> VehicleFleet::availableAt(int depotId) const {
    std::vector<ReliefVehicle*> out;
    for (ReliefVehicle* v : vehicles_) if (v->isAvailable() && v->homeDepotId() == depotId) out.push_back(v);
    std::sort(out.begin(), out.end(), [](const ReliefVehicle* a, const ReliefVehicle* b) {
        if (a->capacityTonnes() != b->capacityTonnes()) return a->capacityTonnes() > b->capacityTonnes();
        return a->id() < b->id();
    });
    return out;
}

// DYNAMIC METHOD DISPATCH: one loop over base pointers, a different evaluateRoute() runs for each concrete type.
void VehicleFleet::printRouteReport(const Mission& mission, std::ostream& os) const {
    os << Fmt::title("ROUTE EVALUATION - Mission " + std::to_string(mission.id()) + " (" + mission.location() + ", corridor damage " +
                     std::to_string(mission.corridorDamage()) + (mission.waterAccessible() ? ", water access)" : ")"))
       << Fmt::col(6) << "ID" << Fmt::col(24) << "Vehicle" << Fmt::col(12) << "Type" << "Result\n" << Fmt::tableLine;
    for (const ReliefVehicle* v : vehicles_) {
        os << Fmt::col(6) << v->id() << Fmt::col(24) << v->name() << Fmt::col(12) << toString(v->type());
        try {
            RouteAssessment a = v->evaluateRoute(mission);            // virtual call through the base pointer
            os << "OK  " << Fmt::fixed1 << a.distanceKm << " km, fuel " << a.fuelRequired << ", ETA " << Fmt::fixed2 << a.etaHours << " h\n";
        } catch (const ReliefException& e) {
            os << "BLOCKED  " << e.what() << '\n';
        }
    }
    os << Fmt::tableLine;
}

void VehicleFleet::printFleet(std::ostream& os) const {
    os << Fmt::title("FLEET (" + std::to_string(vehicles_.size()) + " vehicles, " +
                     std::to_string(ReliefVehicle::totalOperationalVehicles()) + " operational)");
    std::for_each(vehicles_.begin(), vehicles_.end(), [&os](const ReliefVehicle* v) { os << v->describe() << '\n'; });   // virtual describe()
    os << Fmt::tableLine;
}

std::vector<VehicleRecord> VehicleFleet::toRecords() const {
    std::vector<VehicleRecord> out;
    out.reserve(vehicles_.size());
    for (const ReliefVehicle* v : vehicles_) out.push_back(v->toRecord());       // virtual: each type adds its own fields
    return out;
}

// Builds everything first; the current fleet is replaced only if every record is valid.
void VehicleFleet::loadRecords(const std::vector<VehicleRecord>& records) {
    std::vector<std::unique_ptr<ReliefVehicle>> fresh;
    for (const VehicleRecord& r : records) {
        std::unique_ptr<ReliefVehicle> v = createVehicleFromRecord(r);
        for (const auto& existing : fresh)
            if (existing->id() == v->id()) throw InvalidOperationException("Duplicate vehicle ID " + std::to_string(v->id()) + " in file");
        fresh.push_back(std::move(v));
    }
    clear();
    for (auto& v : fresh) add(std::move(v));
}

}  // namespace ReliefOps::Logistics
