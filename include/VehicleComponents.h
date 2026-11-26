#pragma once
// VehicleComponents.h - independent parts that vehicles CONTAIN (UNIT III containership).  [Owner: Rishi]
// These are not base classes: a vehicle HAS-A GPSBeacon and HAS-A EmergencyLifeSupportUnit.
#include <string>
#include "Common.h"

namespace ReliefOps::Logistics {

class GPSBeacon {
public:
    GPSBeacon() = default;
    GPSBeacon(std::string beaconId, Coordinates position);
    const std::string& beaconId() const;
    Coordinates position() const;
    bool isActive() const;
    void activate();
    void deactivate();
    void updatePosition(Coordinates newPosition);
    double distanceTo(const Coordinates& target) const;       // uses the inline distanceKm()
private:
    std::string beaconId_;
    Coordinates position_;
    bool active_ = true;
};

class EmergencyLifeSupportUnit {
public:
    EmergencyLifeSupportUnit() = default;                      // "not installed"
    EmergencyLifeSupportUnit(int medicalBeds, double oxygenHours);
    bool isInstalled() const;
    int medicalBeds() const;
    double oxygenHoursRemaining() const;
    void consumeOxygen(double hours);                          // never below zero
    void recharge();
private:
    int medicalBeds_ = 0;
    double oxygenCapacityHours_ = 0.0;
    double oxygenHoursRemaining_ = 0.0;
};

}  // namespace ReliefOps::Logistics
