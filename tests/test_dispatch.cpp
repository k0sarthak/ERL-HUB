// Stage 7 test driver: binary persistence (atomic save, seek operations) and the transactional dispatch workflow.
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include "DispatchService.h"
#include "IncidentCommander.h"
#include "VehicleTypes.h"
using namespace ReliefOps; using namespace ReliefOps::Logistics; using namespace ReliefOps::Inventory;
namespace fs = std::filesystem;

static int passed = 0, failed = 0;
#define CHECK(c) do { if (c) { ++passed; } else { ++failed; std::cout << "  FAIL line " << __LINE__ << ": " #c "\n"; } } while (0)
template <class E, class F> bool throwsT(F f) { try { f(); } catch (const E&) { return true; } catch (...) { return false; } return false; }
static bool has(const std::string& text, const char* part) { return text.find(part) != std::string::npos; }
static bool near(double a, double b) { return a > b - 1e-6 && a < b + 1e-6; }
static std::string freshDir(const char* name) { fs::path p = fs::temp_directory_path() / name; fs::remove_all(p); return p.string(); }

static VehicleSpec spec(int id, const char* name, double cap, double fuelCap, double fuel, double burn, double speed, int depot = 1) {
    VehicleSpec s; s.id = id; s.name = name; s.capacityTonnes = cap; s.fuelCapacity = fuelCap; s.fuelLevel = fuel;
    s.fuelBurnPerKm = burn; s.cruiseSpeedKmh = speed; s.homeDepotId = depot; s.position = Coordinates{0, 0};
    return s;
}

struct World {                                   // everything DispatchService needs, in construction order
    FileManager files; std::vector<DistributionDepot> depots; VehicleFleet fleet; std::vector<Mission> missions; DispatchService svc;
    explicit World(const std::string& dir) : files(dir), svc(depots, fleet, missions, files) {}
    void standardDepotAndFleet() {
        depots.emplace_back(1, "Delhi Hub", Coordinates{0, 0});
        DistributionDepot& d = depots.back();
        d.addCargo(ReliefCargo(1, "Ration Kit", 500, 2.5, CargoCategory::Ration, Priority::High));
        d.addCargo(ReliefCargo(2, "Trauma Medicine", 100, 0.8, CargoCategory::Medicine, Priority::Critical));
        d.addCargo(ReliefCargo(3, "Clean Water 20L", 200, 20.0, CargoCategory::Water, Priority::Critical));
        d.addCargo(ReliefCargo(4, "Thermal Blanket", 300, 0.6, CargoCategory::Blanket, Priority::Medium));
        fleet.add(std::make_unique<GroundConvoy>(spec(1, "Truck Alpha", 20, 400, 300, 0.5, 40), 2));
        fleet.add(std::make_unique<AerialTransport>(spec(2, "Heli Bravo", 4, 400, 300, 1.2, 180), 300.0, 4));
        fleet.add(std::make_unique<AmphibiousCraft>(spec(3, "Boat Charlie", 8, 300, 200, 0.8, 30), 1));
        fleet.add(std::make_unique<HybridMedicalVehicle>(spec(4, "Medic Delta", 5, 300, 250, 1.0, 60), 2, 2, 6));
        for (int id = 1; id <= 4; ++id) d.registerVehicle(id);
    }
};

int main() {
    // =========================== FileManager ===========================
    {
        FileManager fm(freshDir("erl_t_files"));
        CHECK(fm.loadInventory().empty() && fm.loadVehicles().empty() && fm.dispatchLogCount() == 0);   // first run: nothing yet
        DistributionDepot d(1, "Delhi Hub", Coordinates{0, 0});
        d.addCargo(ReliefCargo(1, "Ration Kit", 500, 2.5, CargoCategory::Ration, Priority::High));
        d.addCargo(ReliefCargo(2, "Trauma Medicine", 100, 0.8, CargoCategory::Medicine, Priority::Critical));
        fm.saveInventory(d.toCargoRecords());
        CHECK(!fs::exists(fm.inventoryPath() + ".tmp"));                                   // temp file renamed away
        std::vector<CargoRecord> inv = fm.loadInventory();
        CHECK(inv.size() == 2 && inv[0].cargoId == 1 && inv[0].quantity == 500 && fromField(inv[1].name, NAME_LEN) == "Trauma Medicine");

        { std::ofstream junk(fm.inventoryPath() + ".tmp", std::ios::binary); junk << "half-written garbage from a crashed save"; }
        CHECK(fm.loadInventory().size() == 2);                                              // original unaffected by stale temp file
        d += ReliefCargo(1, "Ration Kit", 10, 2.5, CargoCategory::Ration, Priority::High);
        fm.saveInventory(d.toCargoRecords());
        CHECK(fm.loadInventory()[0].quantity == 510 && !fs::exists(fm.inventoryPath() + ".tmp"));   // atomic overwrite works

        std::uintmax_t size = fs::file_size(fm.inventoryPath());                            // truncated file -> detected
        fs::resize_file(fm.inventoryPath(), size - 5);
        CHECK(throwsT<FileIOException>([&] { fm.loadInventory(); }));
        { std::ofstream bad(fm.depotsPath(), std::ios::binary); bad << "NOT-A-VALID-ERL-HUB-FILE-AT-ALL"; }
        CHECK(throwsT<FileIOException>([&] { fm.loadDepots(); }));                          // bad magic

        fm.saveDepots({d.toRecord()});
        CHECK(fm.loadDepots().size() == 1 && fromField(fm.loadDepots()[0].location, NAME_LEN) == "Delhi Hub");

        // dispatch log: append + seek-based random access
        for (int i = 1; i <= 5; ++i) {
            DispatchLogRecord r{}; r.dispatchId = i; r.missionId = 100 + i; r.vehicleId = 2; r.depotId = 1; r.tonnes = i * 0.5;
            r.manifestId = i; r.lineCount = 1; r.lines[0] = ManifestLineRecord{1, i * 10, 2.5};
            fm.appendDispatchLog(r);
        }
        CHECK(fm.dispatchLogCount() == 5);
        CHECK(fm.readDispatchLog(3).dispatchId == 4 && fm.readDispatchLog(3).lines[0].quantity == 40);      // seekg to record #3
        CHECK(throwsT<FileIOException>([&] { fm.readDispatchLog(5); }));
        std::vector<DispatchLogRecord> last2 = fm.readLastDispatchLogs(2);
        CHECK(last2.size() == 2 && last2[0].dispatchId == 4 && last2[1].dispatchId == 5);
        CHECK(fm.readLastDispatchLogs(99).size() == 5 && fm.loadDispatchLog().size() == 5);
        { std::ofstream orphan(fm.dispatchLogPath(), std::ios::binary | std::ios::app); orphan << "orphan bytes of a crashed append"; }
        CHECK(fm.dispatchLogCount() == 5 && fm.readLastDispatchLogs(1)[0].dispatchId == 5);                 // count is the commit point
        DispatchLogRecord six{}; six.dispatchId = 6; six.lineCount = 0; fm.appendDispatchLog(six);
        CHECK(fm.dispatchLogCount() == 6 && fm.readDispatchLog(5).dispatchId == 6);
        CHECK(fs::file_size(fm.dispatchLogPath()) == sizeof(FileHeader) + 6 * sizeof(DispatchLogRecord));   // orphan bytes overwritten
        std::vector<DispatchLogRecord> all = fm.loadDispatchLog(); all.pop_back();
        fm.rewriteDispatchLog(all); CHECK(fm.dispatchLogCount() == 5);

        // in-place mission patch (seekg to find, seekp to overwrite one record)
        CHECK(!fm.updateMissionStatusInPlace(1, MissionStatus::Completed));                                 // no file yet
        std::vector<MissionRecord> mrecs;
        for (int i = 1; i <= 3; ++i) mrecs.push_back(Mission(i, "Town " + std::to_string(i), Coordinates{double(i), 0}, EmergencyCategory::Rescue, Priority::Medium, 1.0).toRecord());
        fm.saveMissions(mrecs);
        CHECK(fm.updateMissionStatusInPlace(2, MissionStatus::Failed));
        CHECK(!fm.updateMissionStatusInPlace(99, MissionStatus::Failed));
        std::vector<MissionRecord> back = fm.loadMissions();
        CHECK(back.size() == 3 && back[0].status == 0 && back[1].status == static_cast<int>(MissionStatus::Failed) && back[2].status == 0);
        CHECK(Mission::fromRecord(back[1]).location() == "Town 2");                                         // rest of record untouched

        std::vector<VehicleRecord> vr;
        { HybridMedicalVehicle h(spec(4, "Medic Delta", 5, 300, 250, 1.0, 60), 2, 2, 6); vr.push_back(h.toRecord()); }
        fm.saveVehicles(vr);
        VehicleFleet vf; vf.loadRecords(fm.loadVehicles());
        CHECK(vf.size() == 1 && vf.get(4).type() == VehicleType::Hybrid);
        { std::ofstream blocker(fs::temp_directory_path() / "erl_blocker.txt"); blocker << "regular file"; }
        CHECK(throwsT<FileIOException>([] { FileManager((fs::temp_directory_path() / "erl_blocker.txt" / "sub").string()).saveInventory({}); }));   // folder under a file cannot be created
    }

    // =========================== Dispatch workflow ===========================
    ReliefVehicle::resetStatistics();
    {
        World w(freshDir("erl_t_world1"));
        w.standardDepotAndFleet();
        DistributionDepot& d = w.depots[0];
        Mission m1(1, "Gurugram Clinic", Coordinates{30, 40}, EmergencyCategory::Medical, Priority::Critical, 1.0, 1);
        m1.addSupply(2, 20); m1.addSupply(4, 50);
        Mission m2(2, "Landslide Pass", Coordinates{60, 80}, EmergencyCategory::Rescue, Priority::High, 3.0, 4);
        m2.addSupply(1, 10);
        Mission m3(3, "Far Village", Coordinates{60, 80}, EmergencyCategory::FoodWater, Priority::Medium, 2.5, 0);
        m3.addSupply(3, 100); m3.addSupply(1, 100);
        Mission m4(4, "Big Camp", Coordinates{30, 40}, EmergencyCategory::FoodWater, Priority::Low, 1.0, 0);
        m4.addSupply(3, 500);
        Mission m5(5, "Flooded Valley", Coordinates{60, 80}, EmergencyCategory::Rescue, Priority::High, 3.0, 4, true);
        m5.addSupply(4, 20);
        w.missions = {m1, m2, m3, m4, m5};

        // 1) success: medical Critical mission -> smallest sufficient vehicle (Heli, 4 t), triage allocation + volume allocation
        DispatchResult r1 = w.svc.dispatchMission(1, 1);
        std::cout << r1.message << "\n";
        CHECK(r1.success && r1.vehicleId == 2 && r1.dispatchId == 1 && near(r1.tonnes, 0.046));
        CHECK(d.stockOf(2) == 80 && d.stockOf(4) == 250);
        CHECK(w.fleet.get(2).status() == VehicleStatus::OnMission && near(w.fleet.get(2).fuelLevel(), 240.0));   // 50 km * 1.2
        CHECK(findMission(w.missions, 1).status() == MissionStatus::Assigned && findMission(w.missions, 1).assignedVehicleId() == 2);
        CHECK(d.dispatchRecords().size() == 1 && w.files.dispatchLogCount() == 1);
        CHECK(near(ReliefVehicle::totalDispatchedTonnage(), 0.046));

        // 2) damaged corridor: every candidate blocked -> clean failure, NOTHING changed
        int stock1 = d.stockOf(1);
        DispatchResult r2 = w.svc.dispatchMission(2, 1);
        std::cout << r2.message << "\n";
        CHECK(!r2.success && has(r2.message, "DamagedCorridor"));
        CHECK(d.stockOf(1) == stock1 && w.fleet.get(1).isAvailable() && w.fleet.get(4).isAvailable() && w.fleet.get(3).isAvailable());
        CHECK(findMission(w.missions, 2).status() == MissionStatus::Pending && w.files.dispatchLogCount() == 1);
        CHECK(w.svc.nextDispatchId() == 2 && near(ReliefVehicle::totalDispatchedTonnage(), 0.046));

        // 3) polymorphic ranking: Medic Delta (5 t) is the smallest vehicle that fits 2.5 t
        DispatchResult r3 = w.svc.dispatchMission(3, 1);
        CHECK(r3.success && r3.vehicleId == 4 && near(r3.tonnes, 2.25));
        CHECK(d.stockOf(3) == 100 && d.stockOf(1) == 400 && near(w.fleet.get(4).fuelLevel(), 150.0));

        // 4) insufficient stock -> rejected before anything is touched
        DispatchResult r4 = w.svc.dispatchMission(4, 1);
        CHECK(!r4.success && has(r4.message, "InsufficientStock") && d.stockOf(3) == 100 && w.fleet.get(1).isAvailable());

        // 5) preferred vehicle (boat) can serve the flooded valley that blocked everyone else
        CHECK(!w.svc.dispatchMission(5, 1, 99).success);                                    // unknown vehicle
        CHECK(!w.svc.dispatchMission(5, 1, 4).success);                                     // busy vehicle
        DispatchResult r5 = w.svc.dispatchMission(5, 1, 3);
        CHECK(r5.success && r5.vehicleId == 3 && d.stockOf(4) == 230 && r5.dispatchId == 3);
        CHECK(!w.svc.dispatchMission(5, 1).success);                                        // already assigned
        CHECK(!w.svc.dispatchMission(77, 1).success && !w.svc.dispatchMission(2, 9).success);   // unknown mission / depot

        // 6) everything on disk matches memory and survives a "restart"
        FileManager reopened(w.files.dispatchLogPath().substr(0, w.files.dispatchLogPath().find_last_of("/\\")));
        std::vector<DispatchLogRecord> log = reopened.loadDispatchLog();
        CHECK(log.size() == 3 && log[0].missionId == 1 && log[1].vehicleId == 4 && log[2].depotId == 1);
        DispatchRecord loaded = DispatchRecord::fromRecord(log[1]);
        CHECK(loaded.manifest == d.dispatchRecords()[1].manifest && loaded.manifest.lineCount() == 2 && near(loaded.tonnes, 2.25));
        CHECK(near(ReliefVehicle::totalDispatchedTonnage(), 0.046 + 2.25 + 0.012));
    }
    CHECK(TransportManifest::activeManifests() == 0 && ReliefVehicle::totalOperationalVehicles() == 0);   // no leaks

    // dispatchNext: queue order Critical -> High -> Low (ties by ID), then empty
    {
        World w(freshDir("erl_t_world2"));
        w.standardDepotAndFleet();
        Mission low(1, "Low town", Coordinates{30, 40}, EmergencyCategory::Rescue, Priority::Low, 1.0, 0);
        Mission crit(2, "Critical town", Coordinates{30, 40}, EmergencyCategory::Rescue, Priority::Critical, 1.0, 0);
        Mission high(3, "High town", Coordinates{30, 40}, EmergencyCategory::Rescue, Priority::High, 1.0, 0);
        for (Mission* m : {&low, &crit, &high}) m->addSupply(1, 10);
        w.missions = {low, crit, high};
        w.svc.rebuildQueue(); CHECK(w.svc.queuedCount() == 3 && w.svc.queue().viewNext().id() == 2);
        IncidentCommander cmd; cmd.escalateMission(w.missions[0], Priority::Critical);        // commander escalates mission 1 (ties with 2, ID 1 wins)
        DispatchResult a = w.svc.dispatchNext(1), b = w.svc.dispatchNext(1), c = w.svc.dispatchNext(1), e = w.svc.dispatchNext(1);
        CHECK(a.success && a.missionId == 1 && b.success && b.missionId == 2 && c.success && c.missionId == 3);
        CHECK(!e.success && has(e.message, "No pending"));
        CHECK(w.files.dispatchLogCount() == 3 && w.files.readDispatchLog(0).missionId == 1);
    }

    // overweight / fuel / capacity failures
    {
        World w(freshDir("erl_t_world3"));
        w.depots.emplace_back(1, "Small Hub", Coordinates{0, 0});
        w.depots[0].addCargo(ReliefCargo(3, "Clean Water 20L", 200, 20.0, CargoCategory::Water, Priority::Critical));
        w.fleet.add(std::make_unique<AerialTransport>(spec(2, "Tiny Heli", 1, 400, 300, 1.2, 180), 300.0, 0));
        w.depots[0].registerVehicle(2);
        Mission heavy(1, "Heavy", Coordinates{30, 40}, EmergencyCategory::FoodWater, Priority::High, 0.5, 0); heavy.addSupply(3, 100);   // 2 t on a 1 t heli
        Mission huge(2, "Huge", Coordinates{30, 40}, EmergencyCategory::FoodWater, Priority::High, 50.0, 0); huge.addSupply(3, 1);
        Mission empty(3, "Empty", Coordinates{30, 40}, EmergencyCategory::Rescue, Priority::High, 0.5, 0);
        w.missions = {heavy, huge, empty};
        DispatchResult r = w.svc.dispatchMission(1, 1);
        CHECK(!r.success && has(r.message, "CargoOverweight") && w.depots[0].stockOf(3) == 200 && w.fleet.get(2).isAvailable());
        CHECK(has(w.svc.dispatchMission(2, 1).message, "No available vehicle"));
        CHECK(has(w.svc.dispatchMission(3, 1).message, "no supplies"));
        w.fleet.add(std::make_unique<GroundConvoy>(spec(5, "Dry Truck", 20, 400, 10, 0.5, 40), 2));   // 10 fuel, needs 25 for 50 km
        w.depots[0].registerVehicle(5);
        Mission far(4, "Far", Coordinates{30, 40}, EmergencyCategory::FoodWater, Priority::High, 10.0, 0); far.addSupply(3, 1);
        w.missions.push_back(far);
        DispatchResult f = w.svc.dispatchMission(4, 1);
        CHECK(!f.success && has(f.message, "FuelDepletion") && w.fleet.get(5).fuelLevel() == 10.0);
    }

    // TRANSACTION ROLLBACK: the disk write (last step) fails AFTER stock/fuel/mission were already changed
    {
        ReliefVehicle::resetStatistics();
        std::string dir = freshDir("erl_t_world4");
        fs::create_directories(fs::path(dir) / "dispatch_logs.dat");                             // a folder where the log file should be
        World w(dir);
        w.standardDepotAndFleet();
        Mission m(1, "Clinic", Coordinates{30, 40}, EmergencyCategory::Medical, Priority::Critical, 1.0, 1);
        m.addSupply(2, 20); m.addSupply(4, 50);
        w.missions = {m};
        DispatchResult r = w.svc.dispatchMission(1, 1);
        std::cout << r.message << "\n";
        CHECK(!r.success && has(r.message, "FileIO"));
        DistributionDepot& d = w.depots[0];
        CHECK(d.stockOf(2) == 100 && d.stockOf(4) == 300 && d.dispatchRecords().empty());          // inventory restored
        CHECK(w.fleet.get(2).isAvailable() && near(w.fleet.get(2).fuelLevel(), 300.0) && w.fleet.get(2).assignedMissionId() == 0);   // vehicle restored
        CHECK(w.missions[0].status() == MissionStatus::Pending && w.missions[0].assignedVehicleId() == 0);                         // mission restored
        CHECK(w.svc.nextDispatchId() == 1 && near(ReliefVehicle::totalDispatchedTonnage(), 0.0));    // no counters advanced
        fs::remove_all(fs::path(dir) / "dispatch_logs.dat");                                        // disk problem fixed
        DispatchResult retry = w.svc.dispatchMission(1, 1);
        CHECK(retry.success && retry.dispatchId == 1 && w.files.dispatchLogCount() == 1);           // same mission now dispatches cleanly
    }
    CHECK(TransportManifest::activeManifests() == 0 && ReliefVehicle::totalOperationalVehicles() == 0);

    std::cout << "\n" << passed << " checks passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
