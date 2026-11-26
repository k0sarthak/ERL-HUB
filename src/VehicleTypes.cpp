// VehicleTypes.cpp - concrete vehicles, virtual-inheritance diamond, runtime route evaluation.  [Rishi]
#include "VehicleTypes.h"
#include <algorithm>

namespace ReliefOps::Logistics {

namespace {
// Shared geometry: straight-line distance from the vehicle's GPS beacon, stretched by a detour factor.
RouteAssessment plan(const ReliefVehicle& v, const Mission& m, double detour) {
    RouteAssessment a;
    a.distanceKm = v.gps().distanceTo(m.coordinates()) * detour;
    a.fuelRequired = fuelRequired(a.distanceKm, v.fuelBurnPerKm());
    a.etaHours = a.distanceKm / v.cruiseSpeedKmh();
    return a;
}
}  // namespace

// ============================== GroundConvoy ==============================
GroundConvoy::GroundConvoy(const VehicleSpec& spec, int terrainRating)
    : ReliefVehicle(spec), terrainRating_(terrainRating) {      // ignored when this is the base of a HybridMedicalVehicle
    if (terrainRating_ < 0 || terrainRating_ > 5) throw InvalidOperationException("Terrain rating must be 0-5");
}
VehicleType GroundConvoy::type() const { return VehicleType::Ground; }
int GroundConvoy::terrainRating() const { return terrainRating_; }

RouteAssessment GroundConvoy::evaluateRoute(const Mission& mission) const {
    if (mission.corridorDamage() > terrainRating_)
        throw DamagedCorridorException(mission.id(), mission.corridorDamage(), terrainRating_);
    RouteAssessment a = plan(*this, mission, 1.0 + 0.15 * mission.corridorDamage());   // damaged roads mean detours
    checkFuel(a.fuelRequired);
    return a;
}
std::string GroundConvoy::describe() const { return ReliefVehicle::describe() + " | terrain " + std::to_string(terrainRating_); }
VehicleRecord GroundConvoy::toRecord() const { VehicleRecord r = ReliefVehicle::toRecord(); r.terrainRating = terrainRating_; return r; }

// ============================== AerialTransport ==============================
AerialTransport::AerialTransport(const VehicleSpec& spec, double flightRangeKm, int medicalBeds)
    : ReliefVehicle(spec), flightRangeKm_(flightRangeKm) {
    if (flightRangeKm_ <= 0.0) throw InvalidOperationException("Flight range must be positive");
    if (medicalBeds > 0) installLifeSupport(medicalBeds, medicalBeds * 6.0);   // containership: helicopter carries a life-support unit
}
VehicleType AerialTransport::type() const { return VehicleType::Aerial; }
double AerialTransport::flightRangeKm() const { return flightRangeKm_; }
bool AerialTransport::hasMedicalSupport() const { return lifeSupport().isInstalled(); }

RouteAssessment AerialTransport::evaluateRoute(const Mission& mission) const {
    RouteAssessment a = plan(*this, mission, 1.0);              // flies over damaged corridors
    double usable = std::min(fuelLevel(), flightRangeKm_ * fuelBurnPerKm());   // limited by fuel AND rated range
    if (a.fuelRequired > usable) throw FuelDepletionException(id(), a.fuelRequired, usable);
    return a;
}
std::string AerialTransport::describe() const {
    return ReliefVehicle::describe() + " | range " + std::to_string(static_cast<int>(flightRangeKm_)) + " km, beds " +
           std::to_string(lifeSupport().medicalBeds());
}
VehicleRecord AerialTransport::toRecord() const { VehicleRecord r = ReliefVehicle::toRecord(); r.rangeKm = flightRangeKm_; return r; }

// ============================== AmphibiousCraft ==============================
AmphibiousCraft::AmphibiousCraft(const VehicleSpec& spec, int landTolerance)
    : ReliefVehicle(spec), landTolerance_(landTolerance) {
    if (landTolerance_ < 0 || landTolerance_ > 5) throw InvalidOperationException("Land tolerance must be 0-5");
}
VehicleType AmphibiousCraft::type() const { return VehicleType::Amphibious; }
int AmphibiousCraft::landTolerance() const { return landTolerance_; }

RouteAssessment AmphibiousCraft::evaluateRoute(const Mission& mission) const {
    double detour = 1.0;                                         // water route: direct
    if (!mission.waterAccessible()) {
        if (mission.corridorDamage() > landTolerance_)
            throw DamagedCorridorException(mission.id(), mission.corridorDamage(), landTolerance_);
        detour = 1.0 + 0.25 * mission.corridorDamage();          // slow overland crawl
    }
    RouteAssessment a = plan(*this, mission, detour);
    checkFuel(a.fuelRequired);
    return a;
}
std::string AmphibiousCraft::describe() const { return ReliefVehicle::describe() + " | land tolerance " + std::to_string(landTolerance_); }
VehicleRecord AmphibiousCraft::toRecord() const { VehicleRecord r = ReliefVehicle::toRecord(); r.landTolerance = landTolerance_; return r; }

// ============================== HybridMedicalVehicle (DIAMOND) ==============================
// The most-derived class initialises the shared virtual base ReliefVehicle exactly once; the ReliefVehicle(spec) calls
// inside the GroundConvoy / AmphibiousCraft constructors are skipped.
HybridMedicalVehicle::HybridMedicalVehicle(const VehicleSpec& spec, int terrainRating, int landTolerance, int medicalBeds)
    : ReliefVehicle(spec), GroundConvoy(spec, terrainRating), AmphibiousCraft(spec, landTolerance) {
    if (medicalBeds <= 0) throw InvalidOperationException("A hybrid medical vehicle needs at least one medical bed");
    installLifeSupport(medicalBeds, medicalBeds * 8.0);
}
VehicleType HybridMedicalVehicle::type() const { return VehicleType::Hybrid; }

// Passable by land OR water: try the ground profile first, fall back to the amphibious profile if the corridor is too damaged.
RouteAssessment HybridMedicalVehicle::evaluateRoute(const Mission& mission) const {
    try {
        return GroundConvoy::evaluateRoute(mission);
    } catch (const DamagedCorridorException&) {
        return AmphibiousCraft::evaluateRoute(mission);
    }
}
std::string HybridMedicalVehicle::describe() const {
    return ReliefVehicle::describe() + " | terrain " + std::to_string(terrainRating()) + ", land tol " +
           std::to_string(landTolerance()) + ", beds " + std::to_string(lifeSupport().medicalBeds());
}
VehicleRecord HybridMedicalVehicle::toRecord() const {
    VehicleRecord r = GroundConvoy::toRecord();                  // type() is virtual, so r.type is already Hybrid
    r.landTolerance = landTolerance();
    return r;
}

// ============================== factory ==============================
std::unique_ptr<ReliefVehicle> createVehicleFromRecord(const VehicleRecord& r) {
    VehicleSpec spec;
    spec.id = r.vehicleId;
    spec.name = fromField(r.name, NAME_LEN);
    spec.capacityTonnes = r.capacityTonnes;
    spec.fuelCapacity = r.fuelCapacity;
    spec.fuelLevel = r.fuelLevel;
    spec.fuelBurnPerKm = r.fuelBurnPerKm;
    spec.cruiseSpeedKmh = r.cruiseSpeedKmh;
    spec.homeDepotId = r.homeDepotId;
    spec.position = Coordinates{r.posX, r.posY};

    std::unique_ptr<ReliefVehicle> v;
    switch (static_cast<VehicleType>(r.type)) {
        case VehicleType::Ground:     v = std::make_unique<GroundConvoy>(spec, r.terrainRating); break;
        case VehicleType::Aerial:     v = std::make_unique<AerialTransport>(spec, r.rangeKm, r.medicalBeds); break;
        case VehicleType::Amphibious: v = std::make_unique<AmphibiousCraft>(spec, r.landTolerance); break;
        case VehicleType::Hybrid:     v = std::make_unique<HybridMedicalVehicle>(spec, r.terrainRating, r.landTolerance, r.medicalBeds); break;
        default: throw InvalidOperationException("Unknown vehicle type in record");
    }
    VehicleStatus st = static_cast<VehicleStatus>(r.status);
    if (st == VehicleStatus::OnMission) {
        if (r.assignedMissionId > 0) v->assignMission(r.assignedMissionId);
    } else if (st != VehicleStatus::Available) {
        v->setStatus(st);
    }
    return v;
}

}  // namespace ReliefOps::Logistics
