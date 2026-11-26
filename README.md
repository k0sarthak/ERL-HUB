# ERL-HUB - Post-Earthquake Multi-Agency Emergency Relief Logistics Hub

**Course:** Object-Oriented Programming Using C++ (CIC-211), MAIT  
**Team:** Sarthak Gupta, Rishi  
**Language / toolchain:** standard C++17, GCC / MinGW, VS Code

ERL-HUB is a menu-driven console application that simulates a relief-logistics hub after a major earthquake. It manages relief
supplies, regional distribution depots, a heterogeneous vehicle fleet (ground, aerial, amphibious and a hybrid medical vehicle),
emergency missions, and a **priority-based, transactional dispatch** that either completes fully or changes nothing. All operational
records persist in binary files.

## Build and run

Requires GCC with C++17 (MinGW-w64 GCC 8 or newer on Windows).

```
make            # build  ->  erl-hub (erl-hub.exe on Windows)
make run        # build and start
make test       # build and run the three test programs
make clean
```

Without `make`:

```
g++ -std=c++17 -Wall -Wextra -Iinclude src/*.cpp -o erl-hub
```

The first run creates realistic sample data in `data/`. Menu **9 - OOP Demo Lab** runs live demonstrations of every CIC-211 concept.

## Project structure

```
include/   headers (one per class / module)
src/       implementations and main.cpp
tests/     test_sarthak.cpp, test_rishi.cpp, test_dispatch.cpp
data/      binary data files (created at run time)
docs/      OOP_Concept_Mapping.md (requirement -> class -> file -> how to demonstrate)
```

## Where the CIC-211 concepts live

See **docs/OOP_Concept_Mapping.md** for the full table. In short:

| Unit | Highlights |
|---|---|
| I   | namespaces `ReliefOps::Logistics` / `ReliefOps::Inventory`, overloaded `allocateSupplies`, call/return by reference, inline utilities, friend class `IncidentCommander` |
| II  | `ReliefCargo`, `DistributionDepot`, `TransportVehicle` (= `ReliefVehicle`), static analytics, dynamic `TransportManifest` (deep copy, destructor), operators `+= -= == << >>` |
| III | `ReliefVehicle` hierarchy, **virtual-inheritance diamond** (`HybridMedicalVehicle`), containership (`GPSBeacon`, `EmergencyLifeSupportUnit`), runtime polymorphism, virtual destructor |
| IV  | custom exceptions, binary `std::fstream` persistence with atomic saves and `seekg`/`seekp`, template `PriorityDispatchQueue<T>`, STL, functors, stream manipulators |

## Team split

- **Sarthak:** inventory, depots, missions, `IncidentCommander`, file persistence, dispatch integration, documentation/testing.
- **Rishi:** vehicle hierarchy, hybrid vehicle, components, polymorphism, `PriorityDispatchQueue`, vehicle exceptions.
- **Shared:** main menu, dispatch workflow, operator integration, testing, repository.
