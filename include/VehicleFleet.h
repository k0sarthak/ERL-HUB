#pragma once
// VehicleFleet.h - owns every vehicle through ReliefVehicle* base pointers.  [Owner: Rishi]
// The destructor deletes each element through the base pointer, which only works correctly because
// ReliefVehicle has a virtual destructor (UNIT III runtime-polymorphism requirement).
#include <iosfwd>
#include <memory>
#include <vector>
#include "Mission.h"
#include "ReliefVehicle.h"
#include "Records.h"

namespace ReliefOps::Logistics {

class VehicleFleet {
public:
    VehicleFleet() = default;
    ~VehicleFleet();                                          // delete every ReliefVehicle* (virtual dispatch)
    VehicleFleet(const VehicleFleet&) = delete;
    VehicleFleet& operator=(const VehicleFleet&) = delete;

    void add(std::unique_ptr<ReliefVehicle> vehicle);         // takes ownership; duplicate ID -> InvalidOperationException
    bool contains(int vehicleId) const;
    ReliefVehicle& get(int vehicleId);                        // return by reference; unknown ID -> InvalidOperationException
    const ReliefVehicle& get(int vehicleId) const;
    bool remove(int vehicleId);                               // destroys the vehicle; false if unknown
    void clear();
    std::size_t size() const { return vehicles_.size(); }
    const std::vector<ReliefVehicle*>& all() const { return vehicles_; }

    // Available vehicles registered at a depot, sorted by capacity (largest first) with std::sort.
    std::vector<ReliefVehicle*> availableAt(int depotId) const;

    // Dynamic dispatch demo: calls evaluateRoute() through each base pointer and prints the outcome or the exception text.
    void printRouteReport(const Mission& mission, std::ostream& os) const;
    void printFleet(std::ostream& os) const;                  // table using describe() + Fmt manipulators

    std::vector<VehicleRecord> toRecords() const;
    void loadRecords(const std::vector<VehicleRecord>& records);   // replaces fleet contents

private:
    std::vector<ReliefVehicle*> vehicles_;                    // owning base pointers
};

}  // namespace ReliefOps::Logistics
