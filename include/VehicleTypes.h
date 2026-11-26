#pragma once
// VehicleTypes.h - concrete vehicles, including the virtual-inheritance diamond.  [Owner: Rishi]
//
//                    ReliefVehicle  (abstract, shared virtual base)
//                    /     |     \.
//        GroundConvoy  AerialTransport  AmphibiousCraft
//                    \.             /
//                  HybridMedicalVehicle        (GroundConvoy + AmphibiousCraft)
//
// GroundConvoy and AmphibiousCraft inherit ReliefVehicle VIRTUALLY, so HybridMedicalVehicle contains exactly ONE
// ReliefVehicle sub-object. The most-derived class (HybridMedicalVehicle) must construct ReliefVehicle itself.
#include <memory>
#include "ReliefVehicle.h"

namespace ReliefOps::Logistics {

class GroundConvoy : public virtual ReliefVehicle {
public:
    GroundConvoy(const VehicleSpec& spec, int terrainRating /*max corridor damage passable, 0-5*/);
    VehicleType type() const override;
    RouteAssessment evaluateRoute(const Mission& mission) const override;
    std::string describe() const override;
    VehicleRecord toRecord() const override;
    int terrainRating() const;
private:
    int terrainRating_;
};

class AerialTransport : public virtual ReliefVehicle {
public:
    AerialTransport(const VehicleSpec& spec, double flightRangeKm, int medicalBeds /*0 = cargo only*/);
    VehicleType type() const override;
    RouteAssessment evaluateRoute(const Mission& mission) const override;   // ignores road damage; limited by range
    std::string describe() const override;
    VehicleRecord toRecord() const override;
    double flightRangeKm() const;
    bool hasMedicalSupport() const;
private:
    double flightRangeKm_;
};

class AmphibiousCraft : public virtual ReliefVehicle {
public:
    AmphibiousCraft(const VehicleSpec& spec, int landTolerance /*max corridor damage tolerated when not on water*/);
    VehicleType type() const override;
    RouteAssessment evaluateRoute(const Mission& mission) const override;   // water-accessible missions always passable
    std::string describe() const override;
    VehicleRecord toRecord() const override;
    int landTolerance() const;
private:
    int landTolerance_;
};

// Diamond: must override every virtual that BOTH parents override (type, evaluateRoute, describe, toRecord).
class HybridMedicalVehicle : public GroundConvoy, public AmphibiousCraft {
public:
    HybridMedicalVehicle(const VehicleSpec& spec, int terrainRating, int landTolerance, int medicalBeds);
    VehicleType type() const override;                                      // Hybrid
    RouteAssessment evaluateRoute(const Mission& mission) const override;   // passable by land OR water
    std::string describe() const override;
    VehicleRecord toRecord() const override;
};

// Rebuilds the correct concrete type from a stored record (reads record.type). Caller receives ownership.
std::unique_ptr<ReliefVehicle> createVehicleFromRecord(const VehicleRecord& record);

}  // namespace ReliefOps::Logistics
