# ERL-HUB - CIC-211 OOP Concept Mapping

Maps **every requirement of the CIC-211 Option 2 assignment (ERL-HUB)** to its class/function, source file, and the way to show it during evaluation.
"Demo Lab" = menu **9 - OOP Demo Lab** in the console app (sub-options listed at the end). All implementations exist in `src/`; the test programs in `tests/` exercise them.

Owners: **S** = Sarthak, **R** = Rishi.

## UNIT I - Core Foundations and Call Semantics

| # | Requirement (from assignment PDF) | Implementing class / function | Source file(s) | Owner | How to demonstrate |
|---|---|---|---|---|---|
| I-1 | Namespace `ReliefOps::Logistics` | Mission, TransportManifest, DispatchRecord, vehicles, VehicleFleet, DispatchService, IncidentCommander, PriorityDispatchQueue | Mission.h, TransportManifest.h, ReliefVehicle.h, VehicleTypes.h, DispatchService.h, ... | S+R | Show `namespace ReliefOps::Logistics` blocks; Demo Lab 1 prints qualified names |
| I-2 | Namespace `ReliefOps::Inventory` | ReliefCargo, DistributionDepot, `allocateSupplies` | ReliefCargo.h, DistributionDepot.h | S | Same as above |
| I-3 | Function overloading: volume-based vs priority-based medical allocation | `Inventory::allocateSupplies(depot, cargoId, double payloadTonnes)` and `allocateSupplies(depot, cargoId, int units, Priority urgency)` | DistributionDepot.h / DistributionDepot.cpp | S | Demo Lab 1: call both overloads on the same depot; non-medical cargo or Low urgency is rejected by the second |
| I-4 | Call by reference to update inventory and mission parameters | `allocateSupplies(DistributionDepot&, ...)`, `adjustMission(Mission&, Priority, double)` | DistributionDepot.cpp, Mission.cpp | S | Demo Lab 2: print stock/mission before and after the call, no copies made |
| I-5 | Return by reference to access/update inventory or mission objects | `DistributionDepot::cargoRef(int)`, `findMission(std::vector<Mission>&, int)`, `Mission::supplies()` | DistributionDepot.h, Mission.h | S | Demo Lab 2: modify the returned reference, show the change in the original object |
| I-6 | Inline utility functions for distance and payload calculations | `Logistics::distanceKm`, `payloadTonnes`, `fuelRequired` (inline) | Common.h | S | Show definitions in Common.h; used by route evaluation and manifest weight |
| I-7 | Friend class `IncidentCommander` overriding access barriers | `IncidentCommander` (friend of ReliefCargo, Mission, DistributionDepot): `escalateMission`, `forceMissionStatus`, `forceStockLevel`, `forceTransfer` | IncidentCommander.h/.cpp; `friend class` lines in ReliefCargo.h, Mission.h, DistributionDepot.h | S | Missions menu -> "Commander override": normal `setStatus` rejects Completed->Pending, commander forces it; audit trail printed |

## UNIT II - Encapsulation, Dynamic Memory and Operator Overloading

| # | Requirement | Implementing class / function | Source file(s) | Owner | How to demonstrate |
|---|---|---|---|---|---|
| II-1 | Class `ReliefCargo` with strict data abstraction | `ReliefCargo` (private members, const getters) | ReliefCargo.h/.cpp | S | Try to access `quantity_` directly (compile error, shown in viva) |
| II-2 | Class `DistributionDepot` | `DistributionDepot` | DistributionDepot.h/.cpp | S | Depot menu: list stock, vehicles, dispatch history |
| II-3 | Class `TransportVehicle` | `TransportVehicle` = alias of abstract `ReliefVehicle` (`using TransportVehicle = ReliefVehicle;`) | ReliefVehicle.h | R | Fleet menu |
| II-4 | Information hiding and const correctness | Private data + `const` member functions across all classes | all headers | S+R | Point to `const` getters; `const ReliefCargo& cargo(int) const` vs `ReliefCargo& cargoRef(int)` |
| II-5 | Static members: total dispatched metric tonnage, total operational vehicles | `ReliefVehicle::totalDispatchedTonnage()`, `totalOperationalVehicles()`, `recordDispatchedTonnage()` (static data + static functions) | ReliefVehicle.h/.cpp | R | Dashboard shows both; dispatch a mission and watch tonnage rise; set vehicle to Maintenance and watch operational count fall |
| II-6 | Dynamic memory for transport manifests | `TransportManifest` owns `CargoLine* lines_` allocated with `new[]` | TransportManifest.h/.cpp | S | Demo Lab 4 |
| II-7 | Parameterised constructor | `TransportManifest(int, int, const CargoLine*, size_t)` | TransportManifest.cpp | S | Demo Lab 4 |
| II-8 | Dynamic constructor | `TransportManifest(int, int, size_t capacity)` (capacity chosen at run time) | TransportManifest.cpp | S | Demo Lab 4: user enters capacity |
| II-9 | Deep copy constructor (+ copy assignment) | `TransportManifest(const TransportManifest&)`, `operator=` (copy-and-swap) | TransportManifest.cpp | S | Demo Lab 4: copy, modify the copy, original unchanged; line array addresses differ |
| II-10 | Destructor / no leaks | `~TransportManifest()`, `TransportManifest::activeManifests()` | TransportManifest.cpp | S | Demo Lab 4 prints the live count before / inside / after the scope (returns to its starting value); Dashboard shows "Live manifests"; `tests/test_*` assert 0 at the end |
| II-11 | `+=` restock depot | `DistributionDepot::operator+=(const ReliefCargo&)` (also `ReliefCargo::operator+=(int)`) | DistributionDepot.cpp, ReliefCargo.cpp | S | Inventory menu -> Restock |
| II-12 | `-=` deduct cargo on departure | `DistributionDepot::operator-=` (throws `InsufficientStockException`, never negative); used inside dispatch | DistributionDepot.cpp, DispatchService.cpp | S | Dispatch a mission and see stock drop; try to over-deduct |
| II-13 | `==` verify manifest identity / duplicate cargo | `TransportManifest::operator==` (id, mission, all lines), `ReliefCargo::operator==` (same cargo ID) | TransportManifest.cpp, ReliefCargo.h | S | Demo Lab 3: equal copy -> true; changed line -> false; duplicate add detected |
| II-14 | `<<` display / serialise manifest | `operator<<(ostream&, const TransportManifest&)` | TransportManifest.cpp | S | Console print and text export in Demo Lab 3 |
| II-15 | `>>` accept manifest input | `operator>>(istream&, TransportManifest&)` (reads into a temporary, then swaps) | TransportManifest.cpp | S | Demo Lab 3: type a manifest; invalid input leaves the object unchanged |

## UNIT III - Inheritance, Containership and Polymorphism

| # | Requirement | Implementing class / function | Source file(s) | Owner | How to demonstrate |
|---|---|---|---|---|---|
| III-1 | Base class `ReliefVehicle` | abstract `ReliefVehicle` | ReliefVehicle.h/.cpp | R | Show pure virtuals; try to instantiate (compile error) |
| III-2 | Derived `AerialTransport`, `GroundConvoy`, `AmphibiousCraft` | the three classes, each `: public virtual ReliefVehicle` | VehicleTypes.h/.cpp | R | Fleet menu lists all three types |
| III-3 | Hybrid vehicle via virtual base classes (diamond) | `HybridMedicalVehicle : GroundConvoy, AmphibiousCraft`, both inherit `ReliefVehicle` virtually | VehicleTypes.h/.cpp | R | Demo Lab 5: show a single `id()` (no ambiguity), `sizeof`, and that the Hybrid constructor initialises the virtual base |
| III-4 | Containership: GPSBeacon and EmergencyLifeSupportUnit composed (not inherited) | members `gps_`, `lifeSupport_` of `ReliefVehicle` | VehicleComponents.h/.cpp, ReliefVehicle.h | R | Fleet detail view prints beacon position and beds; explain HAS-A vs IS-A in viva |
| III-5 | Runtime polymorphism: route evaluation through `ReliefVehicle*` | `virtual RouteAssessment evaluateRoute(const Mission&) const` overridden per type; `VehicleFleet::printRouteReport` | VehicleTypes.cpp, VehicleFleet.cpp | R | Demo Lab 6: one loop over base pointers prints a different result per vehicle (ground blocked, air OK, boat OK on water) |
| III-6 | Virtual destructor, correct fleet deallocation | `virtual ~ReliefVehicle()`, `VehicleFleet::~VehicleFleet()` deletes via base pointers | ReliefVehicle.cpp, VehicleFleet.cpp | R | Demo Lab 6: operational-vehicle count rises when a temporary fleet of 4 is created and returns to its old value when the fleet is destroyed (all 4 deleted through `ReliefVehicle*`) |
| III-7 | Polymorphism inside real dispatch | `DispatchService::dispatchMission` ranks vehicles and calls `evaluateRoute` through base pointers | DispatchService.cpp | S+R | Dispatch menu: vehicle selected is the first whose polymorphic route check passes |

## UNIT IV - Streams, Persistence, Exception Safety and STL

| # | Requirement | Implementing class / function | Source file(s) | Owner | How to demonstrate |
|---|---|---|---|---|---|
| IV-1 | Exception framework from `std::exception` | `ReliefException : std::exception` + `CargoOverweightException`, `FuelDepletionException`, `DamagedCorridorException` (+ `InsufficientStockException`, `InvalidOperationException`, `FileIOException`, `EmptyQueueException`) with custom `what()` | Exceptions.h | S+R | Demo Lab 7 triggers each and prints `what()` |
| IV-2 | Binary streams for transit logs and manifest audit records | `FileManager`: `saveVehicles/Inventory/Missions/Depots`, `appendDispatchLog` (manifest lines stored inside each log record) using `std::fstream` + explicit `toRecord()/fromRecord()` | FileManager.h/.cpp, Records.h | S | Persistence menu: save, restart application, load, compare |
| IV-3 | Atomic file updates | write `file.tmp` -> flush -> `std::filesystem::rename` in `saveRecords` / `rewriteDispatchLog` | FileManager.cpp | S | Demo Lab 8 shows the `.tmp` file renamed away after a save; `tests/test_dispatch.cpp` plants a stale half-written `.tmp` and proves the original still loads |
| IV-4 | `seekg()` / `seekp()` in a meaningful operation | `readDispatchLog(index)` (seekg), `appendDispatchLog` (seekp(0) to patch count), `updateMissionStatusInPlace` (seekg to find, seekp to overwrite one record) | FileManager.cpp | S | Demo Lab 8 (and Save/Load menu option 3): jump straight to log record N; Demo Lab 8 patches one mission's status in place and shows the other record is untouched |
| IV-5 | Template class `PriorityDispatchQueue<T>` | `PriorityDispatchQueue<T, Compare>`: `insert`, `removeHighest`, `viewNext`, `empty` | PriorityDispatchQueue.h | R | Demo Lab 9 with `Mission` and `MissionPriorityComparator` |
| IV-6 | STL `std::vector` | fleet, missions, records, manifests lists | many | S+R | Show declarations |
| IV-7 | STL `std::unordered_map` | `DistributionDepot::stock_` (cargoId -> ReliefCargo) | DistributionDepot.h | S | Show stock lookups |
| IV-8 | STL `std::sort`, `std::for_each` | `std::sort` in `DistributionDepot::inventory`, `VehicleFleet::availableAt`, `PriorityDispatchQueue::sortedView`; `std::for_each` in `PriorityDispatchQueue::forEach` and reports | .cpp files, PriorityDispatchQueue.h | S+R | Reports menu: sorted missions and inventory |
| IV-9 | Custom functors for sorting urgent medical needs | `MissionPriorityComparator` (priority, then ID), `MedicalTriageComparator` (medical first) | Mission.h/.cpp | S | Missions menu -> "Sort by priority" / "Medical triage order" |
| IV-10 | User-defined I/O manipulators for tabular manifest printing | `Fmt::col`, `Fmt::rcol`, `Fmt::title`, `Fmt::tableLine`, `Fmt::fixed1/2` | Manipulators.h | S | Any table (manifest, inventory, fleet, dispatch report) |

## Project-level requirements

| Requirement | Where |
|---|---|
| Modular headers / sources, no circular includes | Dependency order in `docs/ProjectReport.md`; every header compiles standalone |
| Transactional dispatch (restore inventory and vehicle state on failure) | `DispatchService::executeTransaction` with `DepotSnapshot`, `VehicleSnapshot`, mission copy |
| No std::string/pointer/vector written to disk | `Records.h` POD structs + `toRecord()/fromRecord()` |
| Input validation, no crashes | Menu input helpers in `main.cpp` (Stage 8) |

## Planned OOP Demo Lab (menu 9)

1. Namespaces and overloaded allocation  2. Reference semantics  3. Operators (`+=`, `-=`, `==`, `<<`, `>>`)  4. Manifest lifecycle (dynamic/deep copy/destructor)  5. Diamond inheritance (Hybrid)  6. Polymorphic route report and fleet deallocation  7. Exceptions  8. Binary file, atomic save and seek demo  9. Priority queue and functors
