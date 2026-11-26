// Stage 4 test driver: inventory, manifest, mission, depot, commander (no vehicle code needed).
#include <iostream>
#include <sstream>
#include "DistributionDepot.h"
#include "IncidentCommander.h"
#include "Mission.h"
#include "PriorityDispatchQueue.h"
#include "ReliefCargo.h"
#include "TransportManifest.h"
using namespace ReliefOps; using namespace ReliefOps::Inventory; using namespace ReliefOps::Logistics;

static int passed = 0, failed = 0;
#define CHECK(c) do { if (c) { ++passed; } else { ++failed; std::cout << "  FAIL line " << __LINE__ << ": " #c "\n"; } } while (0)
template <class E, class F> bool throwsT(F f) { try { f(); } catch (const E&) { return true; } catch (...) { return false; } return false; }

int main() {
    // ---- ReliefCargo ----
    ReliefCargo rations(1, "Ration Kit", 100, 2.5, CargoCategory::Ration, Priority::High);
    rations += 20; CHECK(rations.quantity() == 120);
    rations -= 20; CHECK(rations.quantity() == 100);
    CHECK(throwsT<InsufficientStockException>([&] { rations -= 101; }));
    CHECK(rations.quantity() == 100);                                   // failed deduction changed nothing
    CHECK(throwsT<InvalidOperationException>([&] { rations += 0; }));
    CHECK(rations == ReliefCargo(1, "Other name", 5, 1.0, CargoCategory::Water, Priority::Low));   // same ID = duplicate
    CHECK(!(rations == ReliefCargo(2, "x", 5, 1.0, CargoCategory::Water, Priority::Low)));
    CargoRecord cr = rations.toRecord(7);
    CHECK(ReliefCargo::fromRecord(cr).quantity() == 100 && ReliefCargo::fromRecord(cr).name() == "Ration Kit");

    // ---- TransportManifest: dynamic memory, deep copy, ==, >>, leak counter ----
    {
        CargoLine two[2] = {{1, 10, 2.5}, {2, 5, 1.0}};
        TransportManifest a(100, 7, two, 2);                           // parameterised
        TransportManifest dyn(101, 7, 1);                               // dynamic: grows beyond capacity
        for (int i = 1; i <= 10; ++i) dyn.addLine(CargoLine{i, i, 1.0});
        CHECK(dyn.lineCount() == 10 && dyn.capacity() >= 10);
        TransportManifest b(a);                                         // deep copy
        CHECK(a == b);
        b.addLine(CargoLine{3, 1, 1.0});
        CHECK(!(a == b) && a.lineCount() == 2 && b.lineCount() == 3);   // copy independent of original
        TransportManifest c; c = a; CHECK(c == a);                      // assignment
        c = c; CHECK(c == a);                                           // self-assignment safe
        a.addLine(CargoLine{1, 5, 2.5}); CHECK(a.line(0).quantity == 15 && a.lineCount() == 2);   // duplicate merged
        CHECK(throwsT<InvalidOperationException>([&] { a.line(9); }));
        CHECK(a.containsCargo(2) && !a.containsCargo(99));
        std::istringstream in("200 9 2   1 4 2.5   3 6 10.0");
        TransportManifest m; in >> m;
        CHECK(in && m.id() == 200 && m.lineCount() == 2 && m.totalKg() > 69.9 && m.totalKg() < 70.1);
        std::istringstream bad("300 9 2   1 4 2.5   3 -6 10.0");
        TransportManifest keep(m); bad >> keep; CHECK(!bad && keep == m);   // bad input leaves target untouched
        std::ostringstream out; out << m; CHECK(out.str().find("Manifest #200") != std::string::npos);
        DispatchLogRecord rec{}; rec.missionId = 9; m.fillRecord(rec);
        CHECK(TransportManifest::fromRecord(rec) == m);                 // binary round trip
        std::cout << m;
        CHECK(TransportManifest::activeManifests() > 0);
    }
    CHECK(TransportManifest::activeManifests() == 0);                   // no leaks

    // ---- DistributionDepot ----
    DistributionDepot d1(1, "Delhi Hub", Coordinates{0, 0}), d2(2, "Rohtak Hub", Coordinates{70, 20});
    d1.addCargo(ReliefCargo(1, "Ration Kit", 500, 2.5, CargoCategory::Ration, Priority::High));
    d1.addCargo(ReliefCargo(2, "Trauma Medicine", 80, 0.8, CargoCategory::Medicine, Priority::Critical));
    d1.addCargo(ReliefCargo(3, "Clean Water 20L", 200, 20.0, CargoCategory::Water, Priority::Critical));
    CHECK(throwsT<InvalidOperationException>([&] { d1.addCargo(ReliefCargo(1, "dup", 1, 1, CargoCategory::Ration, Priority::Low)); }));
    d1 += ReliefCargo(1, "Ration Kit", 50, 2.5, CargoCategory::Ration, Priority::High);   // restock existing
    CHECK(d1.stockOf(1) == 550);
    d1 += ReliefCargo(4, "Thermal Blanket", 300, 0.6, CargoCategory::Blanket, Priority::Medium);   // restock new item
    CHECK(d1.hasCargo(4) && d1.stockOf(4) == 300);
    d1 -= ReliefCargo(4, "Thermal Blanket", 100, 0.6, CargoCategory::Blanket, Priority::Medium);
    CHECK(d1.stockOf(4) == 200);
    CHECK(throwsT<InsufficientStockException>([&] { d1 -= ReliefCargo(4, "x", 500, 0.6, CargoCategory::Blanket, Priority::Low); }));
    CHECK(throwsT<InsufficientStockException>([&] { d1 -= ReliefCargo(99, "x", 1, 1, CargoCategory::Blanket, Priority::Low); }));
    CHECK(d1.stockOf(4) == 200);
    d1.cargoRef(2) += 10; CHECK(d1.stockOf(2) == 90);                   // return by reference
    d1.registerVehicle(10); d1.registerVehicle(10); d1.registerVehicle(11);
    CHECK(d1.vehicleIds().size() == 2); d1.unregisterVehicle(11); CHECK(!d1.hasVehicle(11));
    d1.printInventory(std::cout);

    // overloaded allocation
    AllocationResult v = allocateSupplies(d1, 3, 1.0);                  // 1 t / 20 kg = 50 units
    CHECK(v.units == 50 && d1.stockOf(3) == 150);
    AllocationResult huge = allocateSupplies(d1, 3, 100.0);             // limited by stock (150)
    CHECK(huge.units == 150 && d1.stockOf(3) == 0);
    CHECK(throwsT<InsufficientStockException>([&] { allocateSupplies(d1, 3, 1.0); }));
    AllocationResult med = allocateSupplies(d1, 2, 30, Priority::Critical);
    CHECK(med.units == 30 && d1.stockOf(2) == 60);
    CHECK(throwsT<InvalidOperationException>([&] { allocateSupplies(d1, 1, 5, Priority::Critical); }));   // not medical
    CHECK(throwsT<InvalidOperationException>([&] { allocateSupplies(d1, 2, 5, Priority::Low); }));        // urgency too low

    // snapshot / restore (transaction support)
    DepotSnapshot snap = d1.snapshot();
    AllocationResult taken = allocateSupplies(d1, 1, 0.5);              // 0.5 t / 2.5 kg = 200 units
    CHECK(taken.units == 200 && d1.stockOf(1) == 350);
    DispatchRecord dr; dr.dispatchId = 1; dr.missionId = 5; dr.vehicleId = 10; dr.depotId = 1; dr.tonnes = 0.5; dr.timestamp = 1700000000;
    dr.manifest = TransportManifest(1, 5, std::size_t(2)); dr.manifest.addLine(CargoLine{1, 200, 2.5});
    d1.recordDispatch(dr);
    CHECK(d1.dispatchRecords().size() == 1);
    d1.restore(snap);
    CHECK(d1.stockOf(1) == 550 && d1.dispatchRecords().empty());        // stock and history rolled back
    d1.recordDispatch(dr);
    DispatchLogRecord logRec = d1.dispatchRecords()[0].toRecord();
    DispatchRecord back = DispatchRecord::fromRecord(logRec);
    CHECK(back.manifest == dr.manifest && back.vehicleId == 10 && back.timestamp == 1700000000);

    // depot persistence (explicit records)
    DistributionDepot loaded = DistributionDepot::fromRecord(d1.toRecord());
    loaded.loadCargoRecords(d1.toCargoRecords());
    CHECK(loaded.id() == 1 && loaded.location() == "Delhi Hub" && loaded.stockOf(1) == 550 && loaded.stockOf(2) == 60);

    // ---- Mission ----
    Mission m1(1, "Rohtak", Coordinates{70, 20}, EmergencyCategory::Rescue, Priority::Medium, 3.0, 2, false);
    Mission m2(2, "Gurugram", Coordinates{20, 10}, EmergencyCategory::Medical, Priority::Critical, 1.0);
    Mission m3(3, "Noida", Coordinates{15, 5}, EmergencyCategory::FoodWater, Priority::Critical, 2.0);
    Mission m4(4, "Meerut", Coordinates{50, 60}, EmergencyCategory::Medical, Priority::Low, 0.5, 0, true);
    m1.addSupply(1, 100); m1.addSupply(1, 20); CHECK(m1.supplies().size() == 1 && m1.supplies()[0].quantity == 120);
    m1.supplies()[0].quantity = 50; CHECK(m1.supplies()[0].quantity == 50);       // return by reference
    CHECK(throwsT<InvalidOperationException>([&] { for (int i = 2; i <= 12; ++i) m1.addSupply(i, 1); }));   // > 8 lines
    std::vector<Mission> missions{m1, m2, m3, m4};
    adjustMission(findMission(missions, 1), Priority::High, 4.0);
    CHECK(findMission(missions, 1).priority() == Priority::High && findMission(missions, 1).requiredCapacityTonnes() == 4.0);
    CHECK(throwsT<InvalidOperationException>([&] { findMission(missions, 99); }));
    CHECK(throwsT<InvalidOperationException>([&] { adjustMission(missions[0], Priority::Low, -1.0); }));
    CHECK(missions[0].priority() == Priority::High);                    // failed adjust changed nothing
    Mission& r = findMission(missions, 2);
    r.assignVehicle(10); CHECK(r.status() == MissionStatus::Assigned && r.assignedVehicleId() == 10);
    CHECK(throwsT<InvalidOperationException>([&] { r.setPriority(Priority::Low); }));     // not pending any more
    r.setStatus(MissionStatus::InTransit); r.setStatus(MissionStatus::Completed);
    CHECK(throwsT<InvalidOperationException>([&] { r.setStatus(MissionStatus::Pending); }));
    CHECK(throwsT<InvalidOperationException>([&] { Mission bad(9, "", Coordinates{}, EmergencyCategory::Rescue, Priority::Low, 1.0); }));
    Mission rt = Mission::fromRecord(missions[0].toRecord());
    CHECK(rt.id() == 1 && rt.location() == "Rohtak" && rt.priority() == Priority::High && rt.supplies().size() == 8);

    // ---- functors + template queue with Mission ----
    PriorityDispatchQueue<Mission, MissionPriorityComparator> q;
    for (const Mission& m : {m1, m2, m3, m4}) q.insert(m);
    CHECK(q.viewNext().id() == 2);                                      // Critical, lowest ID
    int expect[4] = {2, 3, 1, 4}; bool orderOk = true;                  // Critical 2, Critical 3, High 1, Low 4
    for (int i = 0; i < 4; ++i) orderOk = orderOk && (q.removeHighest().id() == expect[i]);
    CHECK(orderOk && q.empty());
    CHECK(throwsT<EmptyQueueException>([&] { q.removeHighest(); }));
    std::vector<Mission> triage{m1, m2, m3, m4};
    std::sort(triage.begin(), triage.end(), MedicalTriageComparator());
    CHECK(triage[0].id() == 2 && triage[1].id() == 4 && triage[2].id() == 3 && triage[3].id() == 1);   // medical first

    // ---- IncidentCommander (friend) ----
    IncidentCommander cmd("Cmdr Rao");
    Mission done = Mission(20, "Panipat", Coordinates{}, EmergencyCategory::Rescue, Priority::Low, 1.0);
    done.assignVehicle(1); done.setStatus(MissionStatus::InTransit); done.setStatus(MissionStatus::Completed);
    cmd.escalateMission(done, Priority::Critical); CHECK(done.priority() == Priority::Critical);   // normal API would refuse
    cmd.forceMissionStatus(done, MissionStatus::Pending); CHECK(done.status() == MissionStatus::Pending);
    cmd.forceStockLevel(d1, 2, 5); CHECK(d1.stockOf(2) == 5);
    CHECK(throwsT<InvalidOperationException>([&] { cmd.forceStockLevel(d1, 2, -1); }));
    cmd.forceTransfer(d1, d2, 1, 100);                                  // d2 never stocked item 1: created by override
    CHECK(d2.stockOf(1) == 100 && d1.stockOf(1) == 450);
    CHECK(throwsT<InsufficientStockException>([&] { cmd.forceTransfer(d1, d2, 1, 99999); }));
    CHECK(throwsT<InvalidOperationException>([&] { cmd.forceTransfer(d1, d1, 1, 1); }));
    CHECK(cmd.overrideCount() == 4);
    for (const std::string& line : cmd.auditTrail()) std::cout << "  AUDIT " << line << '\n';

    CHECK(TransportManifest::activeManifests() > 0);                    // depots still hold dispatch records
    std::cout << "\n" << passed << " checks passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
