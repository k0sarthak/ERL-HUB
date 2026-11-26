// VehicleComponents.cpp - GPSBeacon and EmergencyLifeSupportUnit (CONTAINERSHIP parts).  [Rishi]
#include "VehicleComponents.h"
#include <algorithm>
#include <utility>
#include "Exceptions.h"

namespace ReliefOps::Logistics {

GPSBeacon::GPSBeacon(std::string beaconId, Coordinates position)
    : beaconId_(std::move(beaconId)), position_(position) {}

const std::string& GPSBeacon::beaconId() const { return beaconId_; }
Coordinates GPSBeacon::position() const { return position_; }
bool GPSBeacon::isActive() const { return active_; }
void GPSBeacon::activate() { active_ = true; }
void GPSBeacon::deactivate() { active_ = false; }
void GPSBeacon::updatePosition(Coordinates newPosition) { position_ = newPosition; }
double GPSBeacon::distanceTo(const Coordinates& target) const { return distanceKm(position_, target); }   // inline utility

EmergencyLifeSupportUnit::EmergencyLifeSupportUnit(int medicalBeds, double oxygenHours)
    : medicalBeds_(medicalBeds), oxygenCapacityHours_(oxygenHours), oxygenHoursRemaining_(oxygenHours) {
    if (medicalBeds_ < 0 || oxygenHours < 0.0) throw InvalidOperationException("Life-support beds and oxygen hours cannot be negative");
}

bool EmergencyLifeSupportUnit::isInstalled() const { return medicalBeds_ > 0; }
int EmergencyLifeSupportUnit::medicalBeds() const { return medicalBeds_; }
double EmergencyLifeSupportUnit::oxygenHoursRemaining() const { return oxygenHoursRemaining_; }

void EmergencyLifeSupportUnit::consumeOxygen(double hours) {
    if (hours < 0.0) throw InvalidOperationException("Oxygen consumption cannot be negative");
    oxygenHoursRemaining_ = std::max(0.0, oxygenHoursRemaining_ - hours);
}
void EmergencyLifeSupportUnit::recharge() { oxygenHoursRemaining_ = oxygenCapacityHours_; }

}  // namespace ReliefOps::Logistics
