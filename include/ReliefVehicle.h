#pragma once
// ReliefVehicle.h - abstract base of the fleet hierarchy (UNIT III) + static analytics (UNIT II).  [Owner: Rishi]
#include <string>
#include "Common.h"
#include "Exceptions.h"
#include "Mission.h"
#include "Records.h"
#include "VehicleComponents.h"

namespace ReliefOps::Logistics {

// All constructor data in one struct so every derived class (and the file loader) shares one signature.
struct VehicleSpec {
    int id = 0;
    std::string name;
    double capacityTonnes = 0.0;
    double fuelCapacity = 0.0;
    double fuelLevel = 0.0;
    double fuelBurnPerKm = 1.0;
    double cruiseSpeedKmh = 50.0;
    int homeDepotId = 0;
    Coordinates position;
};

struct RouteAssessment { double distanceKm = 0.0; double fuelRequired = 0.0; double etaHours = 0.0; };

// Captured before dispatch so a failed dispatch can restore the vehicle exactly.
struct VehicleSnapshot { double fuelLevel = 0.0; VehicleStatus status = VehicleStatus::Available; int assignedMissionId = 0; };

class ReliefVehicle {
public:
    explicit ReliefVehicle(const VehicleSpec& spec);
    virtual ~ReliefVehicle();                                   // VIRTUAL destructor: delete through base pointer is safe
    ReliefVehicle(const ReliefVehicle&) = delete;               // polymorphic objects are never sliced/copied
    ReliefVehicle& operator=(const ReliefVehicle&) = delete;

    // --- const accessors ---------------------------------------------------
    int id() const;
    const std::string& name() const;
    double capacityTonnes() const;
    double fuelLevel() const;
    double fuelCapacity() const;
    double fuelBurnPerKm() const;
    double cruiseSpeedKmh() const;
    int homeDepotId() const;
    VehicleStatus status() const;
    int assignedMissionId() const;
    bool isAvailable() const;
    const GPSBeacon& gps() const;                               // CONTAINERSHIP
    const EmergencyLifeSupportUnit& lifeSupport() const;        // CONTAINERSHIP

    // --- polymorphic interface (dynamic method dispatch) --------------------
    virtual VehicleType type() const = 0;
    // Throws DamagedCorridorException (route impassable) or FuelDepletionException (not enough fuel).
    virtual RouteAssessment evaluateRoute(const Mission& mission) const = 0;
    virtual std::string describe() const;                       // one-line summary used by tables
    virtual VehicleRecord toRecord() const;                     // explicit binary serialisation

    // --- checks / state changes used by dispatch ---------------------------
    void checkPayload(double tonnes) const;                     // throws CargoOverweightException
    void checkFuel(double required) const;                      // throws FuelDepletionException
    void assignMission(int missionId);                          // Available -> OnMission (else InvalidOperationException)
    void releaseFromMission();
    void consumeFuel(double units);                             // throws FuelDepletionException
    void refuel(double units);                                  // capped at fuelCapacity
    void setStatus(VehicleStatus status);                       // keeps the static operational counter correct
    VehicleSnapshot snapshot() const;
    void restore(const VehicleSnapshot& snap);

    // --- UNIT II static analytics -------------------------------------------
    static int totalOperationalVehicles();                      // vehicles not Maintenance/OutOfService
    static double totalDispatchedTonnage();                     // metric tonnes dispatched so far
    static void recordDispatchedTonnage(double tonnes);
    static void resetStatistics();

protected:
    void installLifeSupport(int medicalBeds, double oxygenHours);
    void moveTo(Coordinates position);

private:
    VehicleSpec spec_;
    VehicleStatus status_ = VehicleStatus::Available;
    int assignedMissionId_ = 0;
    GPSBeacon gps_;
    EmergencyLifeSupportUnit lifeSupport_;
    static int operationalVehicles_;
    static double dispatchedTonnage_;
};

using TransportVehicle = ReliefVehicle;    // the Unit II name for the same class

}  // namespace ReliefOps::Logistics
