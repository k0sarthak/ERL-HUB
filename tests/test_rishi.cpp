// Stage 5 test driver: vehicle hierarchy, diamond inheritance, polymorphism, fleet, statics, persistence records.
#include <iostream>
#include <memory>
#include "Mission.h"
#include "VehicleFleet.h"
#include "VehicleTypes.h"
using namespace ReliefOps; using namespace ReliefOps::Logistics;

static int passed = 0, failed = 0;
#define CHECK(c) do { if (c) { ++passed; } else { ++failed; std::cout << "  FAIL line " << __LINE__ << ": " #c "\n"; } } while (0)
template <class E, class F> bool throwsT(F f) { try { f(); } catch (const E&) { return true; } catch (...) { return false; } return false; }

static VehicleSpec spec(int id, const char* name, double cap, double fuelCap, double fuel, double burn, double speed, int depot = 1) {
    VehicleSpec s; s.id = id; s.name = name; s.capacityTonnes = cap; s.fuelCapacity = fuelCap; s.fuelLevel = fuel;
    s.fuelBurnPerKm = burn; s.cruiseSpeedKmh = speed; s.homeDepotId = depot; s.position = Coordinates{0, 0};
    return s;
}

int main() {
    CHECK(ReliefVehicle::totalOperationalVehicles() == 0);
    // Missions 100 km from the depot at (0,0): (60,80).
    Mission blockedLand(1, "Landslide Pass", Coordinates{60, 80}, EmergencyCategory::Medical, Priority::Critical, 2.0, 4, false);
    Mission floodedRoad(2, "Flooded Valley", Coordinates{60, 80}, EmergencyCategory::Rescue, Priority::High, 2.0, 4, true);
    Mission farClear(3, "Far Village", Coordinates{500, 0}, EmergencyCategory::FoodWater, Priority::Medium, 2.0, 0, false);
    Mission nearClear(4, "Near Town", Coordinates{30, 40}, EmergencyCategory::Shelter, Priority::Low, 1.0, 1, false);

    {
        VehicleFleet fleet;
        fleet.add(std::make_unique<GroundConvoy>(spec(1, "Truck Alpha", 20, 400, 300, 0.5, 40), 2));
        fleet.add(std::make_unique<AerialTransport>(spec(2, "Heli Bravo", 4, 400, 300, 1.2, 180), 300.0, 4));
        fleet.add(std::make_unique<AmphibiousCraft>(spec(3, "Boat Charlie", 8, 300, 200, 0.8, 30), 1));
        fleet.add(std::make_unique<HybridMedicalVehicle>(spec(4, "Medic Delta", 5, 300, 250, 1.0, 60), 2, 2, 6));
        CHECK(fleet.size() == 4 && ReliefVehicle::totalOperationalVehicles() == 4);
        CHECK(throwsT<InvalidOperationException>([&] { fleet.add(std::make_unique<GroundConvoy>(spec(1, "Dup", 1, 10, 5, 1, 10), 1)); }));
        CHECK(fleet.size() == 4 && ReliefVehicle::totalOperationalVehicles() == 4);   // rejected duplicate leaked nothing

        // ---- runtime polymorphism through base pointers ----
        const ReliefVehicle* base[4] = {&fleet.get(1), &fleet.get(2), &fleet.get(3), &fleet.get(4)};
        CHECK(base[0]->type() == VehicleType::Ground && base[1]->type() == VehicleType::Aerial &&
              base[2]->type() == VehicleType::Amphibious && base[3]->type() == VehicleType::Hybrid);
        // damage 4, no water: ground (2) blocked, aerial flies, boat (tol 1) blocked, hybrid (2/2) blocked
        CHECK(throwsT<DamagedCorridorException>([&] { base[0]->evaluateRoute(blockedLand); }));
        CHECK(base[1]->evaluateRoute(blockedLand).distanceKm > 99.9 && base[1]->evaluateRoute(blockedLand).distanceKm < 100.1);
        CHECK(throwsT<DamagedCorridorException>([&] { base[2]->evaluateRoute(blockedLand); }));
        CHECK(throwsT<DamagedCorridorException>([&] { base[3]->evaluateRoute(blockedLand); }));
        // damage 4 but water access: ground blocked; aerial, boat and hybrid (via its amphibious profile) pass
        CHECK(throwsT<DamagedCorridorException>([&] { base[0]->evaluateRoute(floodedRoad); }));
        CHECK(base[1]->evaluateRoute(floodedRoad).etaHours > 0.0);
        CHECK(base[2]->evaluateRoute(floodedRoad).fuelRequired > 79.9 && base[2]->evaluateRoute(floodedRoad).fuelRequired < 80.1);   // 100 km * 0.8
        CHECK(base[3]->evaluateRoute(floodedRoad).distanceKm > 99.9);
        // clear but 500 km away: truck needs 250 fuel (has 300) OK; helicopter range 300 -> FuelDepletion
        CHECK(base[0]->evaluateRoute(farClear).fuelRequired > 249.9 && base[0]->evaluateRoute(farClear).fuelRequired < 250.1);
        CHECK(throwsT<FuelDepletionException>([&] { base[1]->evaluateRoute(farClear); }));
        CHECK(throwsT<FuelDepletionException>([&] { base[2]->evaluateRoute(farClear); }));       // boat: 500*0.8=400 > 200
        // damage 1 near town: everything passes, hybrid uses the ground profile first
        CHECK(base[3]->evaluateRoute(nearClear).distanceKm > 57.4 && base[3]->evaluateRoute(nearClear).distanceKm < 57.6);   // 50 * 1.15

        // ---- diamond: ONE ReliefVehicle sub-object inside HybridMedicalVehicle ----
        HybridMedicalVehicle& h = dynamic_cast<HybridMedicalVehicle&>(fleet.get(4));
        const ReliefVehicle* viaGround = static_cast<const GroundConvoy*>(&h);
        const ReliefVehicle* viaBoat = static_cast<const AmphibiousCraft*>(&h);
        CHECK(viaGround == viaBoat);                                     // same shared base
        CHECK(h.id() == 4 && h.terrainRating() == 2 && h.landTolerance() == 2);   // no ambiguity
        CHECK(h.lifeSupport().medicalBeds() == 6 && h.lifeSupport().isInstalled());   // containership
        CHECK(fleet.get(1).lifeSupport().isInstalled() == false);
        CHECK(dynamic_cast<AerialTransport&>(fleet.get(2)).hasMedicalSupport());

        // ---- checks, fuel, state, snapshot/restore ----
        ReliefVehicle& truck = fleet.get(1);
        CHECK(throwsT<CargoOverweightException>([&] { truck.checkPayload(20.5); }));
        truck.checkPayload(20.0);
        VehicleSnapshot snap = truck.snapshot();
        truck.assignMission(9); truck.consumeFuel(100.0);
        CHECK(truck.status() == VehicleStatus::OnMission && truck.fuelLevel() == 200.0 && truck.assignedMissionId() == 9);
        CHECK(throwsT<InvalidOperationException>([&] { truck.assignMission(10); }));             // already busy
        CHECK(throwsT<FuelDepletionException>([&] { truck.consumeFuel(500.0); }));
        CHECK(truck.fuelLevel() == 200.0);                                                        // failed consume changed nothing
        truck.restore(snap);
        CHECK(truck.status() == VehicleStatus::Available && truck.fuelLevel() == 300.0 && truck.assignedMissionId() == 0);
        truck.refuel(1000.0); CHECK(truck.fuelLevel() == 400.0);                                  // capped at capacity
        truck.setStatus(VehicleStatus::Maintenance); CHECK(ReliefVehicle::totalOperationalVehicles() == 3);
        truck.setStatus(VehicleStatus::Available);   CHECK(ReliefVehicle::totalOperationalVehicles() == 4);
        double before = ReliefVehicle::totalDispatchedTonnage();
        ReliefVehicle::recordDispatchedTonnage(2.5); CHECK(ReliefVehicle::totalDispatchedTonnage() == before + 2.5);
        CHECK(throwsT<InvalidOperationException>([] { ReliefVehicle::recordDispatchedTonnage(-1); }));
        ReliefVehicle::resetStatistics(); CHECK(ReliefVehicle::totalDispatchedTonnage() == 0.0);

        // ---- fleet queries ----
        std::vector<ReliefVehicle*> avail = fleet.availableAt(1);
        CHECK(avail.size() == 4 && avail[0]->id() == 1 && avail[1]->id() == 3 && avail[2]->id() == 4 && avail[3]->id() == 2);   // capacity desc
        fleet.get(3).assignMission(5);
        CHECK(fleet.availableAt(1).size() == 3 && fleet.availableAt(2).empty());
        CHECK(throwsT<InvalidOperationException>([&] { fleet.get(99); }));

        // ---- persistence records: type, fields and status survive a round trip ----
        std::vector<VehicleRecord> recs = fleet.toRecords();
        VehicleFleet loaded; loaded.loadRecords(recs);
        CHECK(loaded.size() == 4 && ReliefVehicle::totalOperationalVehicles() == 8);
        for (int id = 1; id <= 4; ++id) CHECK(loaded.get(id).describe() == fleet.get(id).describe());
        CHECK(loaded.get(4).type() == VehicleType::Hybrid && loaded.get(3).status() == VehicleStatus::OnMission);
        CHECK(dynamic_cast<HybridMedicalVehicle&>(loaded.get(4)).landTolerance() == 2);
        std::vector<VehicleRecord> bad = recs; bad.push_back(recs[0]);
        CHECK(throwsT<InvalidOperationException>([&] { VehicleFleet f2; f2.loadRecords(bad); }));  // duplicate ID in file
        bad = recs; bad[0].type = 99;
        CHECK(throwsT<InvalidOperationException>([&] { VehicleFleet f3; f3.loadRecords(bad); }));  // unknown type
        CHECK(fleet.remove(2) && !fleet.remove(2) && fleet.size() == 3);

        // ---- constructor validation ----
        CHECK(throwsT<InvalidOperationException>([] { GroundConvoy g(spec(7, "Bad", 10, 100, 500, 1, 10), 1); }));   // fuel > capacity
        CHECK(throwsT<InvalidOperationException>([] { AerialTransport a(spec(7, "Bad", 10, 100, 50, 1, 10), -5.0, 0); }));
        CHECK(throwsT<InvalidOperationException>([] { HybridMedicalVehicle h2(spec(7, "Bad", 10, 100, 50, 1, 10), 1, 1, 0); }));

        // ---- GPS + life support components ----
        GPSBeacon gps("GPS-TEST", Coordinates{3, 4});
        CHECK(gps.distanceTo(Coordinates{0, 0}) > 4.99 && gps.distanceTo(Coordinates{0, 0}) < 5.01);
        gps.updatePosition(Coordinates{0, 0}); gps.deactivate(); CHECK(!gps.isActive() && gps.position().x == 0.0);
        EmergencyLifeSupportUnit ls(2, 10.0); ls.consumeOxygen(4.0); CHECK(ls.oxygenHoursRemaining() == 6.0);
        ls.consumeOxygen(100.0); CHECK(ls.oxygenHoursRemaining() == 0.0); ls.recharge(); CHECK(ls.oxygenHoursRemaining() == 10.0);

        fleet.printFleet(std::cout);
        fleet.printRouteReport(floodedRoad, std::cout);
        fleet.printRouteReport(blockedLand, std::cout);
    }   // both fleets destroyed here: every vehicle deleted through a ReliefVehicle* (virtual destructor)
    CHECK(ReliefVehicle::totalOperationalVehicles() == 0);

    std::cout << "\n" << passed << " checks passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
