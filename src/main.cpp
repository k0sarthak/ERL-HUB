// main.cpp - ERL-HUB console application (menus, validated input, sample data, OOP Demo Lab).  [Shared: Sarthak + Rishi]
#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>
#include "DispatchService.h"
#include "IncidentCommander.h"
#include "Manipulators.h"
#include "VehicleTypes.h"

using namespace ReliefOps;
using namespace ReliefOps::Logistics;
using namespace ReliefOps::Inventory;
namespace fs = std::filesystem;

namespace {

// =====================================================================================================================
//  Application state
// =====================================================================================================================
struct AppState {
    FileManager files;
    std::vector<DistributionDepot> depots;
    VehicleFleet fleet;                         // owns every vehicle through ReliefVehicle* base pointers
    std::vector<Mission> missions;
    DispatchService svc;
    IncidentCommander commander;
    AppState() : files("data"), svc(depots, fleet, missions, files) {}
};

struct InputClosed {};                          // thrown when stdin ends (Ctrl+Z / Ctrl+D / end of piped input)

// =====================================================================================================================
//  Validated input helpers - nothing the user types can crash the program
// =====================================================================================================================
std::string trim(const std::string& s) {
    std::size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
    return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}

std::string readLine(const std::string& prompt) {
    std::cout << prompt << std::flush;
    std::string line;
    if (!std::getline(std::cin, line)) throw InputClosed();
    return trim(line);
}

void error(const std::string& msg) { std::cout << "  [!] " << msg << '\n'; }
void info(const std::string& msg) { std::cout << "  " << msg << '\n'; }

long readInt(const std::string& prompt, long lo, long hi) {
    for (;;) {
        std::string s = readLine(prompt);
        try {
            std::size_t pos = 0;
            long v = std::stol(s, &pos);
            if (pos != s.size()) throw std::invalid_argument("trailing characters");
            if (v < lo || v > hi) { error("Please enter a number from " + std::to_string(lo) + " to " + std::to_string(hi) + "."); continue; }
            return v;
        } catch (const std::exception&) {
            error("Please enter a whole number.");
        }
    }
}

double readDouble(const std::string& prompt, double lo, double hi) {
    for (;;) {
        std::string s = readLine(prompt);
        try {
            std::size_t pos = 0;
            double v = std::stod(s, &pos);
            if (pos != s.size() || !std::isfinite(v)) throw std::invalid_argument("not a number");
            if (v < lo || v > hi) { error("Please enter a value from " + std::to_string(lo).substr(0, 8) + " to " + std::to_string(hi).substr(0, 8) + "."); continue; }
            return v;
        } catch (const std::exception&) {
            error("Please enter a number.");
        }
    }
}

std::string readName(const std::string& prompt) {              // 1..31 characters: must fit the fixed-width file field
    for (;;) {
        std::string s = readLine(prompt);
        if (s.empty()) { error("This field cannot be empty."); continue; }
        if (s.size() >= NAME_LEN) { error("Maximum " + std::to_string(NAME_LEN - 1) + " characters."); continue; }
        return s;
    }
}

bool confirm(const std::string& question) {
    for (;;) {
        std::string s = readLine(question + " (y/n): ");
        if (s == "y" || s == "Y" || s == "yes") return true;
        if (s == "n" || s == "N" || s == "no") return false;
        error("Please answer y or n.");
    }
}

void pauseScreen() { readLine("\n  Press Enter to continue..."); }

int menu(const std::string& title, const std::vector<std::string>& items, const std::string& zero = "Back") {
    std::cout << Fmt::title(title);
    for (std::size_t i = 0; i < items.size(); ++i) std::cout << "  " << (i + 1) << ". " << items[i] << '\n';
    std::cout << "  0. " << zero << '\n';
    return static_cast<int>(readInt("\n  Choose an option: ", 0, static_cast<long>(items.size())));
}

template <typename F> void guarded(F action) {                   // every menu action: errors are reported, never fatal
    try { action(); } catch (const std::exception& e) { error(e.what()); }
}

Priority readPriority() {
    std::cout << "  Priority: 1 Critical  2 High  3 Medium  4 Low\n";
    return static_cast<Priority>(readInt("  Priority (1-4): ", 1, 4));
}
EmergencyCategory readCategory() {
    std::cout << "  Category: 1 Medical  2 Rescue  3 Food/Water  4 Shelter\n";
    return static_cast<EmergencyCategory>(readInt("  Category (1-4): ", 1, 4));
}
CargoCategory readCargoCategory() {
    std::cout << "  Type: 1 Ration  2 Medicine  3 Water  4 Blanket\n";
    return static_cast<CargoCategory>(readInt("  Type (1-4): ", 1, 4));
}

std::string stamp(long long t) {
    std::time_t tt = static_cast<std::time_t>(t);
    std::ostringstream os;
    os << std::put_time(std::localtime(&tt), "%Y-%m-%d %H:%M");
    return os.str();
}

// =====================================================================================================================
//  Lookup / selection helpers
// =====================================================================================================================
void listDepots(AppState& s) {
    std::cout << '\n' << Fmt::col(6) << "ID" << Fmt::col(26) << "Location" << Fmt::rcol(10) << "Vehicles" << Fmt::rcol(12) << "Stock (t)" << '\n' << Fmt::tableLine;
    for (const DistributionDepot& d : s.depots)
        std::cout << Fmt::col(6) << d.id() << Fmt::col(26) << d.location() << Fmt::rcol(10) << d.vehicleIds().size() << Fmt::rcol(12) << Fmt::fixed2 << d.totalStockTonnes() << '\n';
}

DistributionDepot* pickDepot(AppState& s, const std::string& prompt = "  Depot ID (0 = cancel): ") {
    if (s.depots.empty()) { error("No depots exist yet - add one from the Depots menu."); return nullptr; }
    listDepots(s);
    for (;;) {
        long id = readInt(prompt, 0, 1000000);
        if (id == 0) return nullptr;
        for (DistributionDepot& d : s.depots) if (d.id() == id) return &d;
        error("No depot with that ID.");
    }
}

void printMissionHeader() {
    std::cout << Fmt::col(5) << "ID" << Fmt::col(26) << "Location" << Fmt::col(12) << "Category" << Fmt::col(10) << "Priority" << Fmt::col(11) << "Status"
              << Fmt::rcol(7) << "Cap t" << Fmt::rcol(5) << "Dmg" << Fmt::rcol(6) << "Veh" << '\n' << Fmt::tableLine;
}
void printMissionRow(const Mission& m) {
    std::cout << Fmt::col(5) << m.id() << Fmt::col(26) << m.location() << Fmt::col(12) << toString(m.category()) << Fmt::col(10) << toString(m.priority())
              << Fmt::col(11) << toString(m.status()) << Fmt::rcol(7) << Fmt::fixed1 << m.requiredCapacityTonnes() << Fmt::rcol(5) << m.corridorDamage()
              << Fmt::rcol(6) << m.assignedVehicleId() << '\n';
}
void printMissions(const std::vector<Mission>& list, const std::string& title) {
    std::cout << Fmt::title(title);
    if (list.empty()) { info("(no missions)"); return; }
    printMissionHeader();
    std::for_each(list.begin(), list.end(), printMissionRow);                  // std::for_each
}

Mission* pickMission(AppState& s, const std::string& prompt = "  Mission ID (0 = cancel): ") {
    if (s.missions.empty()) { error("No missions exist yet."); return nullptr; }
    printMissions(s.missions, "MISSIONS");
    for (;;) {
        long id = readInt(prompt, 0, 1000000);
        if (id == 0) return nullptr;
        for (Mission& m : s.missions) if (m.id() == id) return &m;
        error("No mission with that ID.");
    }
}

ReliefVehicle* pickVehicle(AppState& s, const std::string& prompt = "  Vehicle ID (0 = cancel): ") {
    if (s.fleet.size() == 0) { error("The fleet is empty."); return nullptr; }
    s.fleet.printFleet(std::cout);
    for (;;) {
        long id = readInt(prompt, 0, 1000000);
        if (id == 0) return nullptr;
        if (s.fleet.contains(static_cast<int>(id))) return &s.fleet.get(static_cast<int>(id));
        error("No vehicle with that ID.");
    }
}

void printDispatchLogRow(const DispatchLogRecord& r) {
    std::cout << Fmt::col(7) << r.dispatchId << Fmt::col(9) << r.missionId << Fmt::col(9) << r.vehicleId << Fmt::col(7) << r.depotId << Fmt::rcol(9)
              << Fmt::fixed2 << r.tonnes << "  " << stamp(r.timestamp) << "  " << r.lineCount << " line(s)\n";
}
void printDispatchLogHeader() {
    std::cout << Fmt::col(7) << "Disp#" << Fmt::col(9) << "Mission" << Fmt::col(9) << "Vehicle" << Fmt::col(7) << "Depot" << Fmt::rcol(9) << "Tonnes" << "  "
              << Fmt::col(18) << "Time" << "Manifest\n" << Fmt::tableLine;
}

// =====================================================================================================================
//  Persistence glue: objects <-> explicit binary records
// =====================================================================================================================
void saveAll(AppState& s) {
    std::vector<DepotRecord> depotRecs;
    std::vector<CargoRecord> cargoRecs;
    for (const DistributionDepot& d : s.depots) {
        depotRecs.push_back(d.toRecord());
        std::vector<CargoRecord> part = d.toCargoRecords();
        cargoRecs.insert(cargoRecs.end(), part.begin(), part.end());
    }
    std::vector<MissionRecord> missionRecs;
    for (const Mission& m : s.missions) missionRecs.push_back(m.toRecord());
    s.files.saveDepots(depotRecs);                         // each call is an atomic temp-file + rename
    s.files.saveInventory(cargoRecs);
    s.files.saveVehicles(s.fleet.toRecords());
    s.files.saveMissions(missionRecs);
}

bool loadAll(AppState& s) {                                // false = nothing saved yet (first run)
    std::vector<DepotRecord> depotRecs = s.files.loadDepots();
    if (depotRecs.empty()) return false;
    // Parse everything into temporaries first: a corrupt file must not leave the application half-loaded.
    std::vector<CargoRecord> cargoRecs = s.files.loadInventory();
    std::vector<DistributionDepot> newDepots;
    for (const DepotRecord& r : depotRecs) {
        newDepots.push_back(DistributionDepot::fromRecord(r));
        newDepots.back().loadCargoRecords(cargoRecs);
    }
    std::vector<Mission> newMissions;
    for (const MissionRecord& r : s.files.loadMissions()) newMissions.push_back(Mission::fromRecord(r));
    std::vector<DispatchLogRecord> log = s.files.loadDispatchLog();
    std::vector<DispatchRecord> history;
    for (const DispatchLogRecord& r : log) history.push_back(DispatchRecord::fromRecord(r));

    s.fleet.loadRecords(s.files.loadVehicles());           // strong guarantee: old fleet kept if this throws
    s.depots = std::move(newDepots);
    s.missions = std::move(newMissions);
    for (ReliefVehicle* v : s.fleet.all())
        for (DistributionDepot& d : s.depots) if (d.id() == v->homeDepotId()) d.registerVehicle(v->id());

    ReliefVehicle::resetStatistics();
    int maxId = 0;
    for (const DispatchRecord& h : history) {
        for (DistributionDepot& d : s.depots) if (d.id() == h.depotId) d.recordDispatch(h);
        ReliefVehicle::recordDispatchedTonnage(h.tonnes);
        maxId = std::max(maxId, h.dispatchId);
    }
    s.svc.setNextDispatchId(maxId + 1);
    s.svc.rebuildQueue();
    return true;
}

void autosave(AppState& s) {
    try { saveAll(s); info("(data saved)"); } catch (const std::exception& e) { error(std::string("Auto-save failed: ") + e.what()); }
}

// =====================================================================================================================
//  Realistic sample data
// =====================================================================================================================
VehicleSpec makeSpec(int id, const char* name, double cap, double fuelCap, double burn, double speed, int depot, Coordinates pos) {
    VehicleSpec v;
    v.id = id; v.name = name; v.capacityTonnes = cap; v.fuelCapacity = fuelCap; v.fuelLevel = fuelCap;
    v.fuelBurnPerKm = burn; v.cruiseSpeedKmh = speed; v.homeDepotId = depot; v.position = pos;
    return v;
}

void buildSampleData(AppState& s) {
    s.fleet.clear();
    s.depots.clear();
    s.missions.clear();
    ReliefVehicle::resetStatistics();
    s.svc.setNextDispatchId(1);
    s.files.rewriteDispatchLog({});                        // fresh (empty) dispatch history

    s.depots.emplace_back(1, "Delhi Central Hub", Coordinates{0, 0});
    s.depots.emplace_back(2, "Rohtak Field Depot", Coordinates{-55, 20});
    s.depots.emplace_back(3, "Meerut Staging Depot", Coordinates{50, 45});
    const int rations[3] = {800, 400, 500}, medicine[3] = {300, 120, 200}, water[3] = {400, 200, 250}, blankets[3] = {600, 300, 350};
    for (int i = 0; i < 3; ++i) {
        DistributionDepot& d = s.depots[static_cast<std::size_t>(i)];
        d.addCargo(ReliefCargo(1, "Ration Kit", rations[i], 2.5, CargoCategory::Ration, Priority::High));
        d.addCargo(ReliefCargo(2, "Trauma Medicine", medicine[i], 0.8, CargoCategory::Medicine, Priority::Critical));
        d.addCargo(ReliefCargo(3, "Clean Water 20L", water[i], 20.0, CargoCategory::Water, Priority::Critical));
        d.addCargo(ReliefCargo(4, "Thermal Blanket", blankets[i], 0.6, CargoCategory::Blanket, Priority::Medium));
    }
    const Coordinates c1{0, 0}, c2{-55, 20}, c3{50, 45};
    s.fleet.add(std::make_unique<GroundConvoy>(makeSpec(1, "Heavy Truck Alpha", 20, 500, 0.5, 45, 1, c1), 2));
    s.fleet.add(std::make_unique<GroundConvoy>(makeSpec(2, "All-Terrain Bravo", 12, 400, 0.6, 40, 2, c2), 3));
    s.fleet.add(std::make_unique<AerialTransport>(makeSpec(3, "Medevac Heli-1", 3, 400, 1.2, 180, 1, c1), 350.0, 4));
    s.fleet.add(std::make_unique<AerialTransport>(makeSpec(4, "Cargo Heli-2", 6, 500, 1.5, 160, 3, c3), 300.0, 0));
    s.fleet.add(std::make_unique<AmphibiousCraft>(makeSpec(5, "Rescue Boat-1", 8, 300, 0.8, 35, 3, c3), 1));
    s.fleet.add(std::make_unique<HybridMedicalVehicle>(makeSpec(6, "Amphibian Medic-X", 5, 350, 1.0, 60, 1, c1), 2, 2, 6));
    s.fleet.add(std::make_unique<AerialTransport>(makeSpec(7, "SAR Quadcopter-1", 0.5, 60, 0.4, 70, 2, c2), 40.0, 0));
    for (const ReliefVehicle* v : s.fleet.all())
        for (DistributionDepot& d : s.depots) if (d.id() == v->homeDepotId()) d.registerVehicle(v->id());

    Mission m1(1, "Ghaziabad Hospital", Coordinates{20, 15}, EmergencyCategory::Medical, Priority::Critical, 1.0, 1);
    m1.addSupply(2, 40); m1.addSupply(4, 30);
    Mission m2(2, "Sonipat Relief Camp", Coordinates{-30, 60}, EmergencyCategory::FoodWater, Priority::High, 4.0, 2);
    m2.addSupply(3, 80); m2.addSupply(1, 150);
    Mission m3(3, "Flooded Yamuna Bank", Coordinates{25, -30}, EmergencyCategory::Rescue, Priority::Critical, 2.0, 5, true);
    m3.addSupply(4, 60); m3.addSupply(2, 10);
    Mission m4(4, "Rohtak Colony", Coordinates{-70, 35}, EmergencyCategory::Shelter, Priority::Medium, 3.0, 3);
    m4.addSupply(4, 200);
    Mission m5(5, "Meerut Clinic", Coordinates{70, 60}, EmergencyCategory::Medical, Priority::High, 1.5, 4);
    m5.addSupply(2, 30); m5.addSupply(1, 40);
    Mission m6(6, "Noida Sector 62", Coordinates{15, 10}, EmergencyCategory::FoodWater, Priority::Low, 2.0, 0);
    m6.addSupply(3, 50);
    s.missions = {m1, m2, m3, m4, m5, m6};
    s.svc.rebuildQueue();
}

// =====================================================================================================================
//  Dashboard
// =====================================================================================================================
void dashboard(AppState& s) {
    s.svc.rebuildQueue();
    std::unordered_map<int, int> byStatus;
    for (const Mission& m : s.missions) ++byStatus[static_cast<int>(m.status())];
    std::size_t logged = 0;
    try { logged = s.files.dispatchLogCount(); } catch (const std::exception&) {}
    std::cout << Fmt::title("ERL-HUB  -  POST-EARTHQUAKE EMERGENCY RELIEF LOGISTICS HUB");
    std::cout << "  Depots: " << s.depots.size() << "     Vehicles: " << s.fleet.size() << "  (operational: " << ReliefVehicle::totalOperationalVehicles() << ")\n";
    std::cout << "  Missions: pending " << byStatus[0] << ", assigned " << byStatus[1] << ", in transit " << byStatus[2]
              << ", completed " << byStatus[3] << ", failed " << byStatus[4] << "     Queue: " << s.svc.queuedCount() << " waiting\n";
    std::cout << "  Total dispatched: " << Fmt::fixed2 << ReliefVehicle::totalDispatchedTonnage() << " t     Dispatch log: " << logged
              << " record(s)     Live manifests: " << TransportManifest::activeManifests() << "\n";
    if (s.svc.queuedCount() > 0) {
        const Mission& next = s.svc.queue().viewNext();
        std::cout << "  Next in queue: mission " << next.id() << " - " << next.location() << " [" << toString(next.priority()) << "]\n";
    }
    std::cout << '\n' << Fmt::col(6) << "ID" << Fmt::col(26) << "Depot" << Fmt::rcol(10) << "Stock t" << Fmt::rcol(10) << "Vehicles" << Fmt::rcol(11) << "Dispatches" << '\n' << Fmt::tableLine;
    for (const DistributionDepot& d : s.depots)
        std::cout << Fmt::col(6) << d.id() << Fmt::col(26) << d.location() << Fmt::rcol(10) << Fmt::fixed2 << d.totalStockTonnes() << Fmt::rcol(10)
                  << d.vehicleIds().size() << Fmt::rcol(11) << d.dispatchRecords().size() << '\n';
}

// =====================================================================================================================
//  Vehicle management (Rishi's area)
// =====================================================================================================================
void addVehicle(AppState& s) {
    DistributionDepot* depot = pickDepot(s, "  Home depot ID (0 = cancel): ");
    if (!depot) return;
    long id = 0;
    for (;;) {
        id = readInt("  New vehicle ID (positive, 0 = cancel): ", 0, 1000000);
        if (id == 0) return;
        if (!s.fleet.contains(static_cast<int>(id))) break;
        error("That vehicle ID is already used.");
    }
    std::cout << "  Type: 1 Ground convoy  2 Aerial transport  3 Amphibious craft  4 Hybrid medical vehicle\n";
    long type = readInt("  Type (1-4): ", 1, 4);
    VehicleSpec sp;
    sp.id = static_cast<int>(id);
    sp.name = readName("  Name: ");
    sp.capacityTonnes = readDouble("  Capacity (tonnes): ", 0.1, 500);
    sp.fuelCapacity = readDouble("  Fuel capacity (units): ", 1, 10000);
    sp.fuelLevel = readDouble("  Current fuel (0 .. capacity): ", 0, sp.fuelCapacity);
    sp.fuelBurnPerKm = readDouble("  Fuel burn per km: ", 0.01, 50);
    sp.cruiseSpeedKmh = readDouble("  Cruise speed (km/h): ", 1, 1000);
    sp.homeDepotId = depot->id();
    sp.position = depot->coordinates();
    std::unique_ptr<ReliefVehicle> v;
    if (type == 1) {
        v = std::make_unique<GroundConvoy>(sp, static_cast<int>(readInt("  Terrain rating 0-5 (max corridor damage it can pass): ", 0, 5)));
    } else if (type == 2) {
        double range = readDouble("  Flight range (km): ", 1, 5000);
        v = std::make_unique<AerialTransport>(sp, range, static_cast<int>(readInt("  Medical beds (0 = cargo only): ", 0, 20)));
    } else if (type == 3) {
        v = std::make_unique<AmphibiousCraft>(sp, static_cast<int>(readInt("  Land tolerance 0-5 (max corridor damage when not on water): ", 0, 5)));
    } else {
        int terrain = static_cast<int>(readInt("  Terrain rating 0-5: ", 0, 5));
        int land = static_cast<int>(readInt("  Land tolerance 0-5: ", 0, 5));
        v = std::make_unique<HybridMedicalVehicle>(sp, terrain, land, static_cast<int>(readInt("  Medical beds (1-20): ", 1, 20)));
    }
    std::cout << "  Created: " << v->describe() << '\n';
    s.fleet.add(std::move(v));
    depot->registerVehicle(static_cast<int>(id));
}

void vehicleDetails(AppState& s) {
    ReliefVehicle* v = pickVehicle(s);
    if (!v) return;
    std::cout << Fmt::title("VEHICLE " + std::to_string(v->id())) << "  " << v->describe() << '\n'
              << "  Home depot: " << v->homeDepotId() << "   Position: (" << v->gps().position().x << ", " << v->gps().position().y << ")   Beacon: "
              << v->gps().beaconId() << (v->gps().isActive() ? " [active]" : " [off]") << '\n'
              << "  Life support: " << (v->lifeSupport().isInstalled() ? std::to_string(v->lifeSupport().medicalBeds()) + " bed(s), " +
                    std::to_string(static_cast<int>(v->lifeSupport().oxygenHoursRemaining())) + " h oxygen" : std::string("not installed")) << '\n'
              << "  Fuel burn: " << v->fuelBurnPerKm() << " per km   Cruise speed: " << v->cruiseSpeedKmh() << " km/h\n";
}

void changeVehicleStatus(AppState& s) {
    ReliefVehicle* v = pickVehicle(s);
    if (!v) return;
    if (v->status() == VehicleStatus::OnMission) { error("Vehicle is on a mission - complete or fail the mission first (Missions menu)."); return; }
    std::cout << "  1 Available   2 Maintenance   3 Out of service\n";
    long c = readInt("  New status (1-3): ", 1, 3);
    VehicleStatus st = c == 1 ? VehicleStatus::Available : c == 2 ? VehicleStatus::Maintenance : VehicleStatus::OutOfService;
    v->setStatus(st);                                                // keeps the static "operational vehicles" count correct
    info("Status is now " + std::string(toString(st)) + ". Operational vehicles: " + std::to_string(ReliefVehicle::totalOperationalVehicles()));
}

void removeVehicle(AppState& s) {
    ReliefVehicle* v = pickVehicle(s);
    if (!v) return;
    if (v->status() == VehicleStatus::OnMission) { error("Cannot remove a vehicle that is on a mission."); return; }
    if (!confirm("Permanently remove vehicle " + std::to_string(v->id()) + " (" + v->name() + ")")) return;
    int id = v->id();
    for (DistributionDepot& d : s.depots) d.unregisterVehicle(id);
    s.fleet.remove(id);                                              // deleted through the base pointer (virtual destructor)
    info("Vehicle removed.");
}

void vehicleMenu(AppState& s) {
    for (;;) {
        int c = menu("VEHICLE MANAGEMENT", {"View fleet", "Add vehicle", "Vehicle details", "Refuel vehicle", "Change status", "Evaluate routes for a mission", "Remove vehicle"});
        if (c == 0) return;
        guarded([&] {
            switch (c) {
                case 1: s.fleet.printFleet(std::cout); break;
                case 2: addVehicle(s); break;
                case 3: vehicleDetails(s); break;
                case 4: {
                    ReliefVehicle* v = pickVehicle(s);
                    if (!v) break;
                    v->refuel(readDouble("  Fuel to add (units): ", 0, 100000));
                    info("Fuel level: " + std::to_string(static_cast<int>(v->fuelLevel())) + " / " + std::to_string(static_cast<int>(v->fuelCapacity())));
                    break;
                }
                case 5: changeVehicleStatus(s); break;
                case 6: { Mission* m = pickMission(s); if (m) s.fleet.printRouteReport(*m, std::cout); break; }
                case 7: removeVehicle(s); break;
                default: break;
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Inventory management (Sarthak's area)
// =====================================================================================================================
void inventoryMenu(AppState& s) {
    for (;;) {
        int c = menu("INVENTORY MANAGEMENT", {"View depot inventory", "Add new supply type", "Restock (+=)", "Check stock availability", "Deduct stock manually (-=)",
                                                "Commander: force stock level", "Commander: emergency transfer between depots"});
        if (c == 0) return;
        guarded([&] {
            DistributionDepot* depot = pickDepot(s);
            if (!depot) return;
            if (c == 1) { depot->printInventory(std::cout); return; }
            if (c == 2) {
                long id = readInt("  New cargo ID (positive): ", 1, 1000000);
                if (depot->hasCargo(static_cast<int>(id))) { error("That cargo ID already exists in this depot - use Restock."); return; }
                std::string name = readName("  Name: ");
                int qty = static_cast<int>(readInt("  Initial quantity: ", 0, 10000000));
                double kg = readDouble("  Unit weight (kg): ", 0.01, 100000);
                CargoCategory cat = readCargoCategory();
                depot->addCargo(ReliefCargo(static_cast<int>(id), name, qty, kg, cat, readPriority()));
                info("Supply type added.");
                return;
            }
            depot->printInventory(std::cout);
            long id = readInt("  Cargo ID (0 = cancel): ", 0, 1000000);
            if (id == 0) return;
            if (!depot->hasCargo(static_cast<int>(id))) { error("This depot does not stock that cargo."); return; }
            const ReliefCargo& item = depot->cargo(static_cast<int>(id));
            if (c == 4) {
                int want = static_cast<int>(readInt("  Quantity needed: ", 1, 10000000));
                info(depot->hasStock(item.id(), want) ? "Enough stock: " + std::to_string(item.quantity()) + " available." : "INSUFFICIENT: only " + std::to_string(item.quantity()) + " available.");
                return;
            }
            if (c == 3 || c == 5) {
                int qty = static_cast<int>(readInt("  Quantity: ", 1, 10000000));
                ReliefCargo delta(item.id(), item.name(), qty, item.unitWeightKg(), item.category(), item.priority());
                if (c == 3) { *depot += delta; info("Restocked. New quantity: " + std::to_string(depot->stockOf(item.id()))); }
                else if (confirm("Deduct " + std::to_string(qty) + " x " + item.name())) { *depot -= delta; info("Deducted. New quantity: " + std::to_string(depot->stockOf(item.id()))); }
                return;
            }
            if (c == 6) {
                int q = static_cast<int>(readInt("  Set stock level to: ", 0, 10000000));
                if (!confirm("EMERGENCY OVERRIDE: set stock of '" + item.name() + "' to " + std::to_string(q))) return;
                s.commander.forceStockLevel(*depot, item.id(), q);
                info(s.commander.auditTrail().back());
                return;
            }
            if (c == 7) {
                DistributionDepot* to = pickDepot(s, "  Target depot ID (0 = cancel): ");
                if (!to) return;
                int q = static_cast<int>(readInt("  Quantity to transfer: ", 1, 10000000));
                if (!confirm("EMERGENCY OVERRIDE: move " + std::to_string(q) + " x " + item.name() + " to depot " + std::to_string(to->id()))) return;
                s.commander.forceTransfer(*depot, *to, item.id(), q);
                info(s.commander.auditTrail().back());
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Depots
// =====================================================================================================================
void depotMenu(AppState& s) {
    for (;;) {
        int c = menu("DISTRIBUTION DEPOTS", {"List depots", "Add depot", "Depot details and dispatch history"});
        if (c == 0) return;
        guarded([&] {
            if (c == 1) { if (s.depots.empty()) info("(no depots)"); else listDepots(s); }
            else if (c == 2) {
                long id = readInt("  New depot ID (positive): ", 1, 1000000);
                for (const DistributionDepot& d : s.depots) if (d.id() == id) { error("That depot ID already exists."); return; }
                std::string loc = readName("  Location name: ");
                double x = readDouble("  X coordinate (km): ", -10000, 10000), y = readDouble("  Y coordinate (km): ", -10000, 10000);
                s.depots.emplace_back(static_cast<int>(id), loc, Coordinates{x, y});
                info("Depot added.");
            } else {
                DistributionDepot* d = pickDepot(s);
                if (!d) return;
                d->printInventory(std::cout);
                std::cout << "\n  Registered vehicles:";
                if (d->vehicleIds().empty()) std::cout << " none";
                for (int vid : d->vehicleIds()) std::cout << ' ' << vid;
                std::cout << "\n" << Fmt::title("DISPATCH HISTORY - " + d->location());
                if (d->dispatchRecords().empty()) info("(no dispatches yet)");
                for (const DispatchRecord& r : d->dispatchRecords())
                    std::cout << "  Dispatch #" << r.dispatchId << "  mission " << r.missionId << "  vehicle " << r.vehicleId << "  " << Fmt::fixed2 << r.tonnes << " t  " << stamp(r.timestamp) << '\n' << r.manifest;
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Missions
// =====================================================================================================================
void addMission(AppState& s) {
    long id = readInt("  New mission ID (positive, 0 = cancel): ", 0, 1000000);
    if (id == 0) return;
    for (const Mission& m : s.missions) if (m.id() == id) { error("That mission ID already exists."); return; }
    std::string loc = readName("  Disaster location: ");
    double x = readDouble("  X coordinate (km): ", -10000, 10000), y = readDouble("  Y coordinate (km): ", -10000, 10000);
    EmergencyCategory cat = readCategory();
    Priority pr = readPriority();
    double cap = readDouble("  Required transport capacity (tonnes): ", 0.01, 1000);
    int dmg = static_cast<int>(readInt("  Corridor damage 0 (clear) - 5 (destroyed): ", 0, 5));
    bool water = confirm("  Reachable by water");
    Mission m(static_cast<int>(id), loc, Coordinates{x, y}, cat, pr, cap, dmg, water);
    for (;;) {
        long cid = readInt("  Supply cargo ID (0 = " + std::string(m.supplies().empty() ? "cancel mission" : "finish") + "): ", 0, 1000000);
        if (cid == 0) { if (m.supplies().empty()) return; break; }
        m.addSupply(static_cast<int>(cid), static_cast<int>(readInt("  Quantity: ", 1, 10000000)));
        if (m.supplies().size() >= MAX_LINES) { info("Maximum of 8 supply lines reached."); break; }
    }
    s.missions.push_back(m);
    info("Mission " + std::to_string(id) + " created (Pending).");
}

void advanceMission(AppState& s) {
    Mission* m = pickMission(s);
    if (!m) return;
    std::vector<MissionStatus> options;
    switch (m->status()) {
        case MissionStatus::Pending:   options = {MissionStatus::Failed}; break;
        case MissionStatus::Assigned:  options = {MissionStatus::InTransit, MissionStatus::Failed}; break;
        case MissionStatus::InTransit: options = {MissionStatus::Completed, MissionStatus::Failed}; break;
        default: error("This mission is already finished."); return;
    }
    for (std::size_t i = 0; i < options.size(); ++i) std::cout << "  " << (i + 1) << ". " << toString(options[i]) << '\n';
    MissionStatus next = options[static_cast<std::size_t>(readInt("  New status: ", 1, static_cast<long>(options.size()))) - 1];
    if (!confirm("Change mission " + std::to_string(m->id()) + " from " + toString(m->status()) + " to " + toString(next))) return;
    m->setStatus(next);                                              // transition rules enforced
    if ((next == MissionStatus::Completed || next == MissionStatus::Failed) && m->assignedVehicleId() > 0 && s.fleet.contains(m->assignedVehicleId()))
        s.fleet.get(m->assignedVehicleId()).releaseFromMission();     // the vehicle becomes available again
    if (s.files.updateMissionStatusInPlace(m->id(), m->status())) info("(file record patched in place)");
    info("Mission is now " + std::string(toString(m->status())) + ".");
}

void missionMenu(AppState& s) {
    for (;;) {
        int c = menu("MISSION MANAGEMENT", {"List missions", "Add mission", "Mission details", "Adjust priority/capacity (call by reference)", "Sort by priority (functor)",
                                              "Medical triage order (functor)", "Update mission status", "Commander: escalate priority", "Commander: force status"});
        if (c == 0) return;
        guarded([&] {
            if (c == 1) printMissions(s.missions, "MISSIONS");
            else if (c == 2) addMission(s);
            else if (c == 3) {
                Mission* m = pickMission(s);
                if (!m) return;
                std::cout << "  Mission " << m->id() << " - " << m->location() << " at (" << m->coordinates().x << ", " << m->coordinates().y << ")\n  "
                          << toString(m->category()) << ", " << toString(m->priority()) << ", status " << toString(m->status()) << ", needs " << m->requiredCapacityTonnes()
                          << " t, corridor damage " << m->corridorDamage() << (m->waterAccessible() ? ", water access" : "") << "\n  Supplies:";
                for (const SupplyRequirement& r : m->supplies()) std::cout << "  [cargo " << r.cargoId << " x " << r.quantity << "]";
                std::cout << '\n';
            } else if (c == 4) {
                Mission* m = pickMission(s);
                if (!m) return;
                Priority p = readPriority();
                adjustMission(*m, p, readDouble("  New required capacity (tonnes): ", 0.01, 1000));      // passed by reference
                info("Mission updated.");
            } else if (c == 5 || c == 6) {
                std::vector<Mission> sorted = s.missions;
                if (c == 5) std::sort(sorted.begin(), sorted.end(), MissionPriorityComparator());
                else std::sort(sorted.begin(), sorted.end(), MedicalTriageComparator());
                printMissions(sorted, c == 5 ? "MISSIONS BY PRIORITY (then ID)" : "MEDICAL TRIAGE ORDER (medical first, then priority)");
            } else if (c == 7) advanceMission(s);
            else {
                Mission* m = pickMission(s);
                if (!m) return;
                if (c == 8) {
                    Priority p = readPriority();
                    if (!confirm("EMERGENCY OVERRIDE: set mission " + std::to_string(m->id()) + " priority to " + toString(p))) return;
                    s.commander.escalateMission(*m, p);
                } else {
                    std::cout << "  0 Pending  1 Assigned  2 InTransit  3 Completed  4 Failed\n";
                    MissionStatus st = static_cast<MissionStatus>(readInt("  Force status (0-4): ", 0, 4));
                    if (!confirm("EMERGENCY OVERRIDE: force mission " + std::to_string(m->id()) + " to " + toString(st) + " (skips transition rules)")) return;
                    s.commander.forceMissionStatus(*m, st);
                }
                info(s.commander.auditTrail().back());
                s.svc.rebuildQueue();
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Dispatch
// =====================================================================================================================
void reportDispatch(AppState& s, const DispatchResult& r, const DistributionDepot* depot) {
    if (!r.success) { error("Dispatch NOT performed - nothing was changed.\n  " + r.message); return; }
    std::cout << "  SUCCESS: " << r.message << '\n';
    if (depot && !depot->dispatchRecords().empty()) std::cout << depot->dispatchRecords().back().manifest;
    autosave(s);
}

void dispatchMenu(AppState& s) {
    for (;;) {
        int c = menu("DISPATCH CONTROL", {"Show dispatch queue", "Dispatch highest-priority mission", "Dispatch a specific mission", "Preview route evaluation", "View dispatch log (from file)"});
        if (c == 0) return;
        guarded([&] {
            if (c == 1) {
                s.svc.rebuildQueue();
                std::cout << Fmt::title("DISPATCH QUEUE (most urgent first)");
                if (s.svc.queue().empty()) { info("(no pending missions)"); return; }
                printMissionHeader();
                std::vector<Mission> order = s.svc.queue().sortedView();
                for (const Mission& m : order) printMissionRow(m);
            } else if (c == 2) {
                s.svc.rebuildQueue();
                if (s.svc.queue().empty()) { info("No pending missions."); return; }
                const Mission& next = s.svc.queue().viewNext();
                std::cout << "  Next mission: " << next.id() << " - " << next.location() << " [" << toString(next.priority()) << "]\n";
                DistributionDepot* d = pickDepot(s, "  Dispatch from depot ID (0 = cancel): ");
                if (!d || !confirm("Dispatch mission " + std::to_string(next.id()) + " from depot " + std::to_string(d->id()))) return;
                reportDispatch(s, s.svc.dispatchNext(d->id()), d);
            } else if (c == 3) {
                Mission* m = pickMission(s, "  Mission ID to dispatch (0 = cancel): ");
                if (!m) return;
                DistributionDepot* d = pickDepot(s, "  Dispatch from depot ID (0 = cancel): ");
                if (!d) return;
                long vid = readInt("  Vehicle ID (0 = choose automatically): ", 0, 1000000);
                if (!confirm("Dispatch mission " + std::to_string(m->id()) + " from depot " + std::to_string(d->id()))) return;
                reportDispatch(s, s.svc.dispatchMission(m->id(), d->id(), static_cast<int>(vid)), d);
            } else if (c == 4) {
                Mission* m = pickMission(s);
                if (m) s.fleet.printRouteReport(*m, std::cout);
            } else {
                std::size_t count = s.files.dispatchLogCount();
                std::cout << Fmt::title("DISPATCH LOG (" + std::to_string(count) + " record(s) in file)");
                if (count == 0) { info("(empty)"); return; }
                printDispatchLogHeader();
                for (const DispatchLogRecord& r : s.files.readLastDispatchLogs(15)) printDispatchLogRow(r);
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Reports
// =====================================================================================================================
void reportMenu(AppState& s) {
    for (;;) {
        int c = menu("REPORTS AND ANALYTICS", {"Inventory of all depots", "Missions by priority and status", "Fleet summary by type", "Dispatch history of all depots"});
        if (c == 0) return;
        guarded([&] {
            if (c == 1) { for (const DistributionDepot& d : s.depots) d.printInventory(std::cout); }
            else if (c == 2) {
                std::vector<Mission> sorted = s.missions;
                std::sort(sorted.begin(), sorted.end(), MissionPriorityComparator());
                printMissions(sorted, "MISSIONS BY PRIORITY");
            } else if (c == 3) {
                std::unordered_map<int, int> count;
                double fuelPct = 0;
                for (const ReliefVehicle* v : s.fleet.all()) { ++count[static_cast<int>(v->type())]; fuelPct += 100.0 * v->fuelLevel() / v->fuelCapacity(); }
                std::cout << Fmt::title("FLEET SUMMARY");
                for (int t = 1; t <= 4; ++t) std::cout << "  " << Fmt::col(12) << toString(static_cast<VehicleType>(t)) << count[t] << '\n';
                std::cout << "  Operational: " << ReliefVehicle::totalOperationalVehicles() << " of " << s.fleet.size();
                if (s.fleet.size() > 0) std::cout << "     Average fuel: " << Fmt::fixed1 << fuelPct / static_cast<double>(s.fleet.size()) << " %";
                std::cout << '\n';
            } else {
                std::cout << Fmt::title("DISPATCH HISTORY (all depots)");
                bool any = false;
                for (const DistributionDepot& d : s.depots)
                    for (const DispatchRecord& r : d.dispatchRecords()) {
                        any = true;
                        std::cout << "  #" << r.dispatchId << "  " << Fmt::col(22) << d.location() << " mission " << r.missionId << "  vehicle " << r.vehicleId << "  " << Fmt::fixed2 << r.tonnes << " t  " << stamp(r.timestamp) << '\n';
                    }
                if (!any) info("(no dispatches yet)");
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Persistence
// =====================================================================================================================
void persistenceMenu(AppState& s) {
    for (;;) {
        int c = menu("SAVE AND LOAD (binary files in ./data)", {"Save all data now", "Load saved data (replaces current data)", "Read one dispatch-log record (seek)", "Reset to sample data", "Show data file status"});
        if (c == 0) return;
        guarded([&] {
            if (c == 1) { saveAll(s); info("All data saved (atomic temp-file + rename)."); }
            else if (c == 2) { if (confirm("Replace current data with the saved files")) info(loadAll(s) ? "Data loaded." : "No saved data found."); }
            else if (c == 3) {
                std::size_t n = s.files.dispatchLogCount();
                if (n == 0) { info("The dispatch log is empty."); return; }
                long idx = readInt("  Record number (1-" + std::to_string(n) + "): ", 1, static_cast<long>(n));
                std::cout << "  (seekg directly to record " << idx << ")\n";
                printDispatchLogHeader();
                printDispatchLogRow(s.files.readDispatchLog(static_cast<std::size_t>(idx - 1)));
            } else if (c == 4) {
                if (confirm("Discard ALL current data and restore the sample data")) { buildSampleData(s); saveAll(s); info("Sample data restored and saved."); }
            } else {
                for (const std::string& p : {s.files.depotsPath(), s.files.inventoryPath(), s.files.vehiclesPath(), s.files.missionsPath(), s.files.dispatchLogPath()}) {
                    std::cout << "  " << Fmt::col(34) << p;
                    if (s.files.fileExists(p)) std::cout << fs::file_size(p) << " bytes\n"; else std::cout << "(not created yet)\n";
                }
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  OOP Demo Lab - live demonstrations for the evaluator (each one runs real project code)
// =====================================================================================================================
VehicleSpec demoSpec(int id, const char* name, double cap, double fuel) {
    VehicleSpec v;
    v.id = id; v.name = name; v.capacityTonnes = cap; v.fuelCapacity = 500; v.fuelLevel = fuel;
    v.fuelBurnPerKm = 1.0; v.cruiseSpeedKmh = 60; v.homeDepotId = 1; v.position = Coordinates{0, 0};
    return v;
}

void demoOverloads() {
    std::cout << Fmt::title("DEMO 1 - Namespaces, function overloading, inline utilities (Unit I)");
    DistributionDepot depot(99, "Demo Depot", Coordinates{0, 0});
    depot.addCargo(ReliefCargo(1, "Ration Kit", 100, 2.5, CargoCategory::Ration, Priority::High));
    depot.addCargo(ReliefCargo(2, "Trauma Medicine", 50, 0.8, CargoCategory::Medicine, Priority::Critical));
    std::cout << "  Namespaces: ReliefOps::Inventory (allocateSupplies, ReliefCargo, DistributionDepot), ReliefOps::Logistics (vehicles, missions, distanceKm).\n";
    double payload = readDouble("  Payload for VOLUME-based allocation of ration kits (0.01 - 0.25 t): ", 0.01, 0.25);
    AllocationResult a = Inventory::allocateSupplies(depot, 1, payload);
    std::cout << "  allocateSupplies(depot, id, double tonnes)        -> " << a.units << " kits, " << Fmt::fixed2 << a.tonnes << " t; stock left " << depot.stockOf(1) << '\n';
    AllocationResult b = Inventory::allocateSupplies(depot, 2, 10, Priority::Critical);
    std::cout << "  allocateSupplies(depot, id, int units, Priority)  -> " << b.units << " medicine units; stock left " << depot.stockOf(2) << '\n';
    try { Inventory::allocateSupplies(depot, 2, 5, Priority::Low); } catch (const std::exception& e) { std::cout << "  Low-urgency triage is refused: " << e.what() << '\n'; }
    std::cout << "  Inline utilities: distanceKm((0,0),(3,4)) = " << Logistics::distanceKm(Coordinates{0, 0}, Coordinates{3, 4})
              << ",  payloadTonnes(100 units x 2.5 kg) = " << Logistics::payloadTonnes(100, 2.5) << " t\n";
}

void demoReferences() {
    std::cout << Fmt::title("DEMO 2 - Call by reference and return by reference (Unit I)");
    Mission m(1, "Demo Town", Coordinates{1, 1}, EmergencyCategory::Rescue, Priority::Low, 1.0);
    m.addSupply(1, 10);
    std::vector<Mission> list{m};
    std::cout << "  Before: priority " << toString(list[0].priority()) << ", capacity " << list[0].requiredCapacityTonnes() << " t\n";
    adjustMission(findMission(list, 1), Priority::Critical, 2.5);        // findMission RETURNS a reference; adjustMission TAKES a reference
    std::cout << "  After adjustMission(findMission(list, 1), Critical, 2.5): priority " << toString(list[0].priority()) << ", capacity " << list[0].requiredCapacityTonnes() << " t (same object, no copy)\n";
    DistributionDepot depot(99, "Demo Depot", Coordinates{0, 0});
    depot.addCargo(ReliefCargo(1, "Ration Kit", 100, 2.5, CargoCategory::Ration, Priority::High));
    ReliefCargo& ref = depot.cargoRef(1);                                 // return by reference
    ref += 25;
    std::cout << "  ReliefCargo& ref = depot.cargoRef(1); ref += 25;  -> depot stock is now " << depot.stockOf(1) << '\n';
    ReliefCargo copy = depot.cargo(1);                                    // a COPY, for contrast
    copy += 1000;
    std::cout << "  ReliefCargo copy = depot.cargo(1); copy += 1000;   -> depot stock is still " << depot.stockOf(1) << " (copy changed, original untouched)\n";
}

void demoOperators() {
    std::cout << Fmt::title("DEMO 3 - Operator overloading: += -= == << >> (Unit II)");
    DistributionDepot depot(99, "Demo Depot", Coordinates{0, 0});
    depot.addCargo(ReliefCargo(1, "Ration Kit", 100, 2.5, CargoCategory::Ration, Priority::High));
    depot += ReliefCargo(1, "Ration Kit", 50, 2.5, CargoCategory::Ration, Priority::High);
    std::cout << "  depot += 50 kits  -> stock " << depot.stockOf(1) << '\n';
    depot -= ReliefCargo(1, "Ration Kit", 30, 2.5, CargoCategory::Ration, Priority::High);
    std::cout << "  depot -= 30 kits  -> stock " << depot.stockOf(1) << '\n';
    try { depot -= ReliefCargo(1, "Ration Kit", 500, 2.5, CargoCategory::Ration, Priority::High); } catch (const std::exception& e) { std::cout << "  depot -= 500 kits -> refused: " << e.what() << '\n'; }
    std::cout << "  Duplicate-cargo check (cargo == cargo, same ID): "
              << (ReliefCargo(1, "A", 1, 1, CargoCategory::Ration, Priority::Low) == ReliefCargo(1, "B", 9, 2, CargoCategory::Water, Priority::High) ? "same item" : "different") << '\n';
    CargoLine lines[2] = {{1, 40, 2.5}, {2, 10, 0.8}};
    TransportManifest a(301, 5, lines, 2), b(a);
    std::cout << "  manifest a == identical copy b: " << (a == b ? "true" : "false") << '\n';
    b.addLine(CargoLine{3, 5, 20.0});
    std::cout << "  after adding a cargo line to b, a == b: " << (a == b ? "true" : "false") << '\n';
    std::string text = readLine("  Type a manifest for operator>> as  'id mission count  cargoId qty kg ...'  (Enter = sample): ");
    if (text.empty()) text = "302 7 2  1 40 2.5  3 10 20.0";
    std::istringstream in(text);
    TransportManifest typed;
    if (in >> typed) std::cout << "  Read with operator>>, shown with operator<<:\n" << typed; else std::cout << "  operator>> rejected that input (the manifest object was left unchanged).\n";
}

void demoManifestLifecycle() {
    std::cout << Fmt::title("DEMO 4 - Dynamic memory: constructors, deep copy, destructor (Unit II)");
    std::cout << "  Live manifests before: " << TransportManifest::activeManifests() << '\n';
    {
        std::size_t cap = static_cast<std::size_t>(readInt("  Capacity for the DYNAMIC constructor (1-20): ", 1, 20));
        TransportManifest original(1, 5, cap);                            // dynamic constructor: new CargoLine[cap]
        original.addLine(CargoLine{1, 10, 2.5});
        TransportManifest copy(original);                                 // DEEP copy constructor: own array
        copy.addLine(CargoLine{2, 4, 0.8});
        std::cout << "  original has " << original.lineCount() << " line(s), deep copy has " << copy.lineCount() << " (changing the copy did not affect the original)\n"
                  << "  capacity " << original.capacity() << ", live manifests inside scope: " << TransportManifest::activeManifests() << '\n';
        TransportManifest assigned;
        assigned = copy;                                                  // deep copy assignment (copy-and-swap)
        std::cout << "  assigned == copy: " << (assigned == copy ? "true" : "false") << ", live manifests: " << TransportManifest::activeManifests() << '\n';
    }                                                                     // destructors run here: delete[] lines_
    std::cout << "  Live manifests after leaving the scope (destructors ran): " << TransportManifest::activeManifests() << '\n';
}

void demoDiamond() {
    std::cout << Fmt::title("DEMO 5 - Multiple + virtual inheritance: the diamond (Unit III)");
    HybridMedicalVehicle h(demoSpec(900, "Demo Hybrid", 5, 400), 2, 2, 6);
    GroundConvoy* g = &h;
    AmphibiousCraft* a = &h;
    const ReliefVehicle* viaGround = g;
    const ReliefVehicle* viaBoat = a;
    std::cout << "  HybridMedicalVehicle : GroundConvoy, AmphibiousCraft   (both inherit ReliefVehicle VIRTUALLY)\n"
              << "  ReliefVehicle sub-object reached through GroundConvoy:   " << static_cast<const void*>(viaGround) << '\n'
              << "  ReliefVehicle sub-object reached through AmphibiousCraft: " << static_cast<const void*>(viaBoat) << '\n'
              << "  Same sub-object (diamond resolved, exactly one copy): " << (viaGround == viaBoat ? "YES" : "NO") << '\n'
              << "  sizeof: ReliefVehicle " << sizeof(ReliefVehicle) << ", GroundConvoy " << sizeof(GroundConvoy) << ", AmphibiousCraft " << sizeof(AmphibiousCraft)
              << ", HybridMedicalVehicle " << sizeof(HybridMedicalVehicle) << '\n'
              << "  h.id() is unambiguous: " << h.id() << ";  type via base pointer: " << toString(viaGround->type()) << '\n'
              << "  " << h.describe() << '\n'
              << "  dynamic_cast back from the virtual base succeeds: " << (dynamic_cast<const HybridMedicalVehicle*>(viaBoat) != nullptr ? "yes" : "no")
              << "  (static_cast is illegal across a virtual base)\n";
}

void demoPolymorphism(AppState& s) {
    std::cout << Fmt::title("DEMO 6 - Runtime polymorphism and virtual destructor (Unit III)");
    if (!s.missions.empty()) {
        Mission* m = pickMission(s, "  Evaluate every vehicle for mission ID (0 = skip): ");
        if (m) s.fleet.printRouteReport(*m, std::cout);               // one loop over ReliefVehicle*, different evaluateRoute() per type
    }
    std::cout << "\n  Operational vehicles now: " << ReliefVehicle::totalOperationalVehicles() << '\n';
    {
        VehicleFleet temp;
        temp.add(std::make_unique<GroundConvoy>(demoSpec(901, "Temp Truck", 10, 100), 1));
        temp.add(std::make_unique<AerialTransport>(demoSpec(902, "Temp Heli", 3, 100), 200.0, 2));
        temp.add(std::make_unique<AmphibiousCraft>(demoSpec(903, "Temp Boat", 6, 100), 1));
        temp.add(std::make_unique<HybridMedicalVehicle>(demoSpec(904, "Temp Hybrid", 4, 100), 2, 2, 3));
        std::cout << "  After creating a temporary fleet of 4 (stored as ReliefVehicle*): " << ReliefVehicle::totalOperationalVehicles() << '\n';
    }                                                                     // ~VehicleFleet deletes each element through the base pointer
    std::cout << "  After the fleet is destroyed (virtual destructors ran for all 4):  " << ReliefVehicle::totalOperationalVehicles() << '\n';
}

void demoExceptions() {
    std::cout << Fmt::title("DEMO 7 - Custom exceptions derived from std::exception (Unit IV)");
    auto attempt = [](const std::string& label, auto action) {
        try { action(); std::cout << "  " << label << ": no error\n"; }
        catch (const std::exception& e) { std::cout << "  " << label << "\n     what(): " << e.what() << '\n'; }
    };
    GroundConvoy truck(demoSpec(910, "Demo Truck", 2, 10), 1);
    attempt("CargoOverweightException (5 t on a 2 t truck)", [&] { truck.checkPayload(5.0); });
    attempt("FuelDepletionException (300 km with 10 fuel units)", [&] { truck.evaluateRoute(Mission(2, "Far", Coordinates{300, 0}, EmergencyCategory::Rescue, Priority::High, 1.0, 0)); });
    attempt("DamagedCorridorException (damage 4, truck passes 1)", [&] { truck.evaluateRoute(Mission(3, "Pass", Coordinates{30, 40}, EmergencyCategory::Rescue, Priority::High, 1.0, 4)); });
    attempt("InsufficientStockException (deduct 10 from 5)", [&] { ReliefCargo c(1, "Kit", 5, 1.0, CargoCategory::Ration, Priority::Low); c -= 10; });
    attempt("InvalidOperationException (mission ID 0)", [&] { Mission bad(0, "x", Coordinates{0, 0}, EmergencyCategory::Rescue, Priority::Low, 1.0); });
    attempt("EmptyQueueException (remove from empty queue)", [&] { PriorityDispatchQueue<Mission, MissionPriorityComparator> q; q.removeHighest(); });
    attempt("FileIOException (data folder cannot be created)", [&] {
        fs::path blocker = fs::temp_directory_path() / "erl_hub_blocker.txt";
        { std::ofstream f(blocker); f << "a regular file where a folder is needed"; }
        FileManager((blocker / "sub").string()).saveInventory({});
    });
}

void demoBinaryFiles() {
    std::cout << Fmt::title("DEMO 8 - Binary files, atomic save, seekg()/seekp() (Unit IV)");
    fs::path dir = fs::path("data") / "demo";
    fs::remove_all(dir);
    FileManager fm(dir.string());
    for (int i = 1; i <= 3; ++i) {
        DispatchLogRecord r{};
        r.dispatchId = i; r.missionId = 10 + i; r.vehicleId = 2; r.depotId = 1; r.tonnes = 0.5 * i; r.timestamp = static_cast<long long>(std::time(nullptr));
        fm.appendDispatchLog(r);                                      // seekp(end) write record, then seekp(0) patch the header count
    }
    std::cout << "  3 records appended. File size " << fs::file_size(fm.dispatchLogPath()) << " bytes = header " << sizeof(FileHeader) << " + 3 x " << sizeof(DispatchLogRecord) << '\n';
    DispatchLogRecord second = fm.readDispatchLog(1);                 // seekg straight to record #2
    std::cout << "  readDispatchLog(1) used seekg to jump to record 2: dispatch #" << second.dispatchId << ", mission " << second.missionId << ", " << second.tonnes << " t\n";
    std::vector<MissionRecord> recs;
    recs.push_back(Mission(1, "Town A", Coordinates{1, 1}, EmergencyCategory::Rescue, Priority::Low, 1.0).toRecord());
    recs.push_back(Mission(2, "Town B", Coordinates{2, 2}, EmergencyCategory::Medical, Priority::High, 1.0).toRecord());
    fm.saveMissions(recs);
    std::cout << "  saveMissions wrote missions.dat.tmp then renamed it: temp file left behind? " << (fs::exists(fm.missionsPath() + ".tmp") ? "yes" : "no (atomic replace done)") << '\n';
    fm.updateMissionStatusInPlace(2, MissionStatus::Failed);          // seekg to find the record, seekp to overwrite only that record
    std::vector<MissionRecord> back = fm.loadMissions();
    std::cout << "  updateMissionStatusInPlace(2, Failed): mission 1 status " << toString(static_cast<MissionStatus>(back[0].status))
              << ", mission 2 status " << toString(static_cast<MissionStatus>(back[1].status)) << " (only one record rewritten)\n";
    std::cout << "  Records are explicit POD structs (Records.h): no std::string, pointer or vector is ever written raw.\n";
    fs::remove_all(dir);
}

void demoQueue(AppState& s) {
    std::cout << Fmt::title("DEMO 9 - Template PriorityDispatchQueue<T> and functors (Unit IV)");
    if (s.missions.empty()) { info("Add some missions first."); return; }
    PriorityDispatchQueue<Mission, MissionPriorityComparator> q;
    for (const Mission& m : s.missions) q.insert(m);
    std::cout << "  Inserted " << q.size() << " missions. empty()? " << (q.empty() ? "yes" : "no") << ".  viewNext(): mission " << q.viewNext().id() << " ["
              << toString(q.viewNext().priority()) << "]\n  Removing highest priority first (priority, then lower ID):";
    while (!q.empty()) std::cout << ' ' << q.removeHighest().id();
    std::cout << "\n  Same missions with std::sort + MedicalTriageComparator (medical first):";
    std::vector<Mission> list = s.missions;
    std::sort(list.begin(), list.end(), MedicalTriageComparator());
    std::for_each(list.begin(), list.end(), [](const Mission& m) { std::cout << ' ' << m.id() << (m.category() == EmergencyCategory::Medical ? "(med)" : ""); });
    std::cout << '\n';
}

void demoLab(AppState& s) {
    for (;;) {
        int c = menu("OOP DEMO LAB (CIC-211)", {"Unit I   - Namespaces, overloading, inline", "Unit I   - Call / return by reference", "Unit II  - Operator overloading", "Unit II  - Dynamic memory and deep copy",
                                                "Unit III - Diamond (virtual inheritance)", "Unit III - Polymorphism and virtual destructor", "Unit IV  - Custom exceptions",
                                                "Unit IV  - Binary files and seek operations", "Unit IV  - Template queue and functors"});
        if (c == 0) return;
        guarded([&] {
            switch (c) {
                case 1: demoOverloads(); break;
                case 2: demoReferences(); break;
                case 3: demoOperators(); break;
                case 4: demoManifestLifecycle(); break;
                case 5: demoDiamond(); break;
                case 6: demoPolymorphism(s); break;
                case 7: demoExceptions(); break;
                case 8: demoBinaryFiles(); break;
                case 9: demoQueue(s); break;
                default: break;
            }
        });
        pauseScreen();
    }
}

// =====================================================================================================================
//  Start-up
// =====================================================================================================================
bool initialise(AppState& s) {
    try {
        if (loadAll(s)) {
            info("Saved data loaded: " + std::to_string(s.depots.size()) + " depots, " + std::to_string(s.fleet.size()) + " vehicles, " + std::to_string(s.missions.size()) + " missions.");
        } else {
            buildSampleData(s);
            saveAll(s);
            info("First run: realistic sample data created and saved in ./data");
        }
    } catch (const std::exception& e) {
        error(std::string("Saved data could not be read: ") + e.what());
        if (!confirm("Start with fresh sample data (this overwrites the damaged files)")) {
            info("The damaged files were left untouched. Exiting.");
            return false;
        }
        buildSampleData(s);
        saveAll(s);
    }
    return true;
}

}  // namespace

int main() {
    try {
        AppState s;
        std::cout << "\n  ERL-HUB - Post-Earthquake Multi-Agency Emergency Relief Logistics Hub\n  CIC-211 Object-Oriented Programming Using C++  |  Sarthak Gupta, Rishi\n\n";
        if (!initialise(s)) return 1;
        for (;;) {
            int c = menu("MAIN MENU", {"Dashboard", "Vehicle management", "Inventory management", "Distribution depots", "Mission management", "Dispatch control",
                                       "Reports and analytics", "Save / load data", "OOP Demo Lab"}, "Exit");
            switch (c) {
                case 1: guarded([&] { dashboard(s); }); pauseScreen(); break;
                case 2: vehicleMenu(s); break;
                case 3: inventoryMenu(s); break;
                case 4: depotMenu(s); break;
                case 5: missionMenu(s); break;
                case 6: dispatchMenu(s); break;
                case 7: reportMenu(s); break;
                case 8: persistenceMenu(s); break;
                case 9: demoLab(s); break;
                default:
                    if (confirm("Save all data before exiting")) autosave(s);
                    std::cout << "\n  ERL-HUB closed. Stay safe.\n";
                    return 0;
            }
        }
    } catch (const InputClosed&) {
        std::cout << "\n  Input closed - exiting.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Fatal error: " << e.what() << '\n';
        return 1;
    }
}
