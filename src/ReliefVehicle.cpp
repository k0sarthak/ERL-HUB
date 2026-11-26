// ReliefVehicle.cpp - abstract base: state, checks, static analytics.  [Rishi]
#include "ReliefVehicle.h"
#include <algorithm>
#include <iomanip>
#include <sstream>

namespace ReliefOps::Logistics {

int ReliefVehicle::operationalVehicles_ = 0;          // UNIT II: static data members
double ReliefVehicle::dispatchedTonnage_ = 0.0;

namespace {
bool isOperationalStatus(VehicleStatus s) { return s == VehicleStatus::Available || s == VehicleStatus::OnMission; }
}

ReliefVehicle::ReliefVehicle(const VehicleSpec& spec)
    : spec_(spec), gps_("GPS-" + std::to_string(spec.id), spec.position) {
    if (spec_.id <= 0) throw InvalidOperationException("Vehicle ID must be positive");
    if (spec_.name.empty()) throw InvalidOperationException("Vehicle needs a name");
    if (spec_.capacityTonnes <= 0.0) throw InvalidOperationException("Vehicle capacity must be positive");
    if (spec_.fuelCapacity <= 0.0 || spec_.fuelLevel < 0.0 || spec_.fuelLevel > spec_.fuelCapacity)
        throw InvalidOperationException("Fuel level must be between 0 and the fuel capacity");
    if (spec_.fuelBurnPerKm <= 0.0 || spec_.cruiseSpeedKmh <= 0.0)
        throw InvalidOperationException("Fuel burn and cruise speed must be positive");
    ++operationalVehicles_;                            // counted only after validation succeeded (status starts Available)
}

// VIRTUAL destructor: deleting any vehicle through a ReliefVehicle* runs the full derived destructor chain first.
ReliefVehicle::~ReliefVehicle() {
    if (isOperationalStatus(status_)) --operationalVehicles_;
}

int ReliefVehicle::id() const { return spec_.id; }
const std::string& ReliefVehicle::name() const { return spec_.name; }
double ReliefVehicle::capacityTonnes() const { return spec_.capacityTonnes; }
double ReliefVehicle::fuelLevel() const { return spec_.fuelLevel; }
double ReliefVehicle::fuelCapacity() const { return spec_.fuelCapacity; }
double ReliefVehicle::fuelBurnPerKm() const { return spec_.fuelBurnPerKm; }
double ReliefVehicle::cruiseSpeedKmh() const { return spec_.cruiseSpeedKmh; }
int ReliefVehicle::homeDepotId() const { return spec_.homeDepotId; }
VehicleStatus ReliefVehicle::status() const { return status_; }
int ReliefVehicle::assignedMissionId() const { return assignedMissionId_; }
bool ReliefVehicle::isAvailable() const { return status_ == VehicleStatus::Available; }
const GPSBeacon& ReliefVehicle::gps() const { return gps_; }
const EmergencyLifeSupportUnit& ReliefVehicle::lifeSupport() const { return lifeSupport_; }

std::string ReliefVehicle::describe() const {
    std::ostringstream os;
    os << std::fixed << std::setprecision(1) << '[' << spec_.id << "] " << spec_.name << " (" << toString(type()) << ") cap "
       << spec_.capacityTonnes << " t, fuel " << spec_.fuelLevel << '/' << spec_.fuelCapacity << ", " << toString(status_);
    if (assignedMissionId_ > 0) os << " (mission " << assignedMissionId_ << ')';
    return os.str();
}

VehicleRecord ReliefVehicle::toRecord() const {
    VehicleRecord r{};
    r.vehicleId = spec_.id;
    r.type = static_cast<int>(type());                 // virtual call: the derived class decides
    r.status = static_cast<int>(status_);
    r.assignedMissionId = assignedMissionId_;
    r.homeDepotId = spec_.homeDepotId;
    r.medicalBeds = lifeSupport_.medicalBeds();
    copyToField(r.name, NAME_LEN, spec_.name);
    r.capacityTonnes = spec_.capacityTonnes;
    r.fuelCapacity = spec_.fuelCapacity;
    r.fuelLevel = spec_.fuelLevel;
    r.fuelBurnPerKm = spec_.fuelBurnPerKm;
    r.cruiseSpeedKmh = spec_.cruiseSpeedKmh;
    r.posX = gps_.position().x;
    r.posY = gps_.position().y;
    return r;                                          // derived classes add their own fields
}

void ReliefVehicle::checkPayload(double tonnes) const {
    if (tonnes > spec_.capacityTonnes) throw CargoOverweightException(spec_.id, tonnes, spec_.capacityTonnes);
}
void ReliefVehicle::checkFuel(double required) const {
    if (required > spec_.fuelLevel) throw FuelDepletionException(spec_.id, required, spec_.fuelLevel);
}

void ReliefVehicle::assignMission(int missionId) {
    if (missionId <= 0) throw InvalidOperationException("Invalid mission ID");
    if (status_ != VehicleStatus::Available)
        throw InvalidOperationException("Vehicle " + std::to_string(spec_.id) + " is not available (" + toString(status_) + ")");
    status_ = VehicleStatus::OnMission;                // still operational: counter unchanged
    assignedMissionId_ = missionId;
}

void ReliefVehicle::releaseFromMission() {
    if (status_ == VehicleStatus::OnMission) status_ = VehicleStatus::Available;
    assignedMissionId_ = 0;
}

void ReliefVehicle::consumeFuel(double units) {
    if (units < 0.0) throw InvalidOperationException("Fuel consumption cannot be negative");
    checkFuel(units);
    spec_.fuelLevel -= units;
}
void ReliefVehicle::refuel(double units) {
    if (units < 0.0) throw InvalidOperationException("Refuel amount cannot be negative");
    spec_.fuelLevel = std::min(spec_.fuelCapacity, spec_.fuelLevel + units);
}

// Keeps the static "operational vehicles" counter correct when a vehicle enters/leaves service.
void ReliefVehicle::setStatus(VehicleStatus status) {
    bool was = isOperationalStatus(status_), now = isOperationalStatus(status);
    status_ = status;
    if (was && !now) --operationalVehicles_;
    if (!was && now) ++operationalVehicles_;
    if (status_ != VehicleStatus::OnMission) assignedMissionId_ = 0;
}

VehicleSnapshot ReliefVehicle::snapshot() const { return VehicleSnapshot{spec_.fuelLevel, status_, assignedMissionId_}; }

void ReliefVehicle::restore(const VehicleSnapshot& snap) {
    spec_.fuelLevel = snap.fuelLevel;
    setStatus(snap.status);
    assignedMissionId_ = snap.assignedMissionId;
}

int ReliefVehicle::totalOperationalVehicles() { return operationalVehicles_; }
double ReliefVehicle::totalDispatchedTonnage() { return dispatchedTonnage_; }
void ReliefVehicle::recordDispatchedTonnage(double tonnes) {
    if (tonnes < 0.0) throw InvalidOperationException("Dispatched tonnage cannot be negative");
    dispatchedTonnage_ += tonnes;
}
// Resets only the dispatched-tonnage analytic; the operational count always mirrors live objects.
void ReliefVehicle::resetStatistics() { dispatchedTonnage_ = 0.0; }

void ReliefVehicle::installLifeSupport(int medicalBeds, double oxygenHours) {
    lifeSupport_ = EmergencyLifeSupportUnit(medicalBeds, oxygenHours);
}
void ReliefVehicle::moveTo(Coordinates position) { gps_.updatePosition(position); }

}  // namespace ReliefOps::Logistics
