// DispatchService.cpp - transactional, priority-based dispatch workflow.  [Sarthak + Rishi's vehicle hooks]
#include "DispatchService.h"
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace ReliefOps::Logistics {

using Inventory::AllocationResult;
using Inventory::DepotSnapshot;
using Inventory::DistributionDepot;
using Inventory::ReliefCargo;

namespace {
bool isUrgent(Priority p) { return p == Priority::Critical || p == Priority::High; }
}

DispatchService::DispatchService(std::vector<DistributionDepot>& depots, VehicleFleet& fleet,
                                 std::vector<Mission>& missions, FileManager& files)
    : depots_(depots), fleet_(fleet), missions_(missions), files_(files) {}

// Refreshes the queue from the real missions, so priorities changed by IncidentCommander are never stale.
void DispatchService::rebuildQueue() {
    queue_.clear();
    for (const Mission& m : missions_) if (m.isPending()) queue_.insert(m);
}

DistributionDepot& DispatchService::findDepot(int depotId) {
    for (DistributionDepot& d : depots_) if (d.id() == depotId) return d;
    throw InvalidOperationException("Depot " + std::to_string(depotId) + " not found");
}

// Vehicles registered at the depot, available and large enough; smallest sufficient vehicle first (saves big trucks).
std::vector<ReliefVehicle*> DispatchService::rankCandidates(const Mission& mission, const DistributionDepot& depot,
                                                            int preferredVehicleId) const {
    std::vector<ReliefVehicle*> out;
    if (preferredVehicleId != 0) {
        ReliefVehicle& v = fleet_.get(preferredVehicleId);          // throws if unknown
        if (!depot.hasVehicle(v.id())) throw InvalidOperationException("Vehicle " + std::to_string(v.id()) + " is not registered at depot " + std::to_string(depot.id()));
        if (!v.isAvailable()) throw InvalidOperationException("Vehicle " + std::to_string(v.id()) + " is not available (" + toString(v.status()) + ")");
        out.push_back(&v);
        return out;
    }
    for (int id : depot.vehicleIds()) {
        if (!fleet_.contains(id)) continue;
        ReliefVehicle& v = fleet_.get(id);
        if (v.isAvailable() && v.capacityTonnes() >= mission.requiredCapacityTonnes()) out.push_back(&v);
    }
    std::sort(out.begin(), out.end(), [](const ReliefVehicle* a, const ReliefVehicle* b) {
        if (a->capacityTonnes() != b->capacityTonnes()) return a->capacityTonnes() < b->capacityTonnes();
        return a->id() < b->id();
    });
    return out;
}

// Pure validation + manifest construction: nothing is modified here.
TransportManifest DispatchService::buildManifest(const Mission& mission, const DistributionDepot& depot) const {
    if (mission.supplies().empty()) throw InvalidOperationException("Mission " + std::to_string(mission.id()) + " lists no supplies");
    TransportManifest manifest(nextDispatchId_, mission.id(), mission.supplies().size());
    for (const SupplyRequirement& s : mission.supplies()) {
        const ReliefCargo& item = depot.cargo(s.cargoId);           // unknown cargo -> InvalidOperationException
        if (!depot.hasStock(s.cargoId, s.quantity)) throw InsufficientStockException(s.cargoId, s.quantity, depot.stockOf(s.cargoId));
        manifest.addLine(CargoLine{s.cargoId, s.quantity, item.unitWeightKg()});
    }
    return manifest;
}

// Steps 2-5 of the workflow. ALL-OR-NOTHING: any exception restores depot, vehicle and mission before it propagates.
DispatchResult DispatchService::executeTransaction(Mission& mission, DistributionDepot& depot, ReliefVehicle& vehicle,
                                                   const TransportManifest& manifest) {
    const DepotSnapshot depotBefore = depot.snapshot();
    const VehicleSnapshot vehicleBefore = vehicle.snapshot();
    const Mission missionBefore = mission;
    try {
        RouteAssessment route = vehicle.evaluateRoute(mission);                  // polymorphic call through the base reference
        for (std::size_t i = 0; i < manifest.lineCount(); ++i) {
            const CargoLine& line = manifest.line(i);
            const ReliefCargo& item = depot.cargo(line.cargoId);
            if (item.isMedical()) {
                if (isUrgent(mission.priority())) {
                    Inventory::allocateSupplies(depot, line.cargoId, line.quantity, mission.priority());      // overload 2: medical triage
                } else {
                    ReliefCargo outgoing(item.id(), item.name(), line.quantity, item.unitWeightKg(), item.category(), item.priority());
                    depot -= outgoing;                                                                       // operator-=: deduct on departure
                }
            } else {
                AllocationResult r = Inventory::allocateSupplies(depot, line.cargoId, payloadTonnes(line.quantity, line.unitWeightKg));   // overload 1: volume
                if (r.units != line.quantity) throw InvalidOperationException("Volume allocation mismatch for cargo " + std::to_string(line.cargoId));
            }
        }
        vehicle.consumeFuel(route.fuelRequired);
        vehicle.assignMission(mission.id());
        mission.assignVehicle(vehicle.id());

        DispatchRecord record;
        record.dispatchId = nextDispatchId_;
        record.missionId = mission.id();
        record.vehicleId = vehicle.id();
        record.depotId = depot.id();
        record.tonnes = manifest.totalTonnes();
        record.timestamp = static_cast<long long>(std::time(nullptr));
        record.manifest = manifest;                                              // deep copy
        depot.recordDispatch(record);
        files_.appendDispatchLog(record.toRecord());                             // last step that can fail (disk)

        // ---- commit point: only non-failing bookkeeping below ----
        ReliefVehicle::recordDispatchedTonnage(record.tonnes);
        DispatchResult result;
        result.success = true;
        result.dispatchId = nextDispatchId_++;
        result.missionId = mission.id();
        result.vehicleId = vehicle.id();
        result.tonnes = record.tonnes;
        std::ostringstream msg;
        msg << std::fixed << std::setprecision(2) << "Dispatch #" << result.dispatchId << ": " << vehicle.name() << " (ID " << vehicle.id()
            << ") carries " << record.tonnes << " t to " << mission.location() << ", ETA " << route.etaHours << " h";
        result.message = msg.str();
        return result;
    } catch (...) {
        depot.restore(depotBefore);
        vehicle.restore(vehicleBefore);
        mission = missionBefore;
        throw;
    }
}

DispatchResult DispatchService::dispatchMission(int missionId, int depotId, int preferredVehicleId) {
    DispatchResult failure;
    failure.missionId = missionId;
    try {
        Mission& mission = findMission(missions_, missionId);                    // return by reference
        if (!mission.isPending())
            throw InvalidOperationException("Mission " + std::to_string(missionId) + " is not pending (" + toString(mission.status()) + ")");
        DistributionDepot& depot = findDepot(depotId);
        TransportManifest manifest = buildManifest(mission, depot);              // checks stock, mutates nothing
        std::vector<ReliefVehicle*> candidates = rankCandidates(mission, depot, preferredVehicleId);
        if (candidates.empty())
            throw InvalidOperationException("No available vehicle at depot " + std::to_string(depotId) + " with capacity >= " +
                                            std::to_string(mission.requiredCapacityTonnes()) + " t");
        std::string reasons;
        for (ReliefVehicle* v : candidates) {
            try {
                v->checkPayload(manifest.totalTonnes());                         // CargoOverweightException
                v->evaluateRoute(mission);                                       // virtual: DamagedCorridor / FuelDepletion
                return executeTransaction(mission, depot, *v, manifest);
            } catch (const CargoOverweightException& e) {
                reasons += std::string("\n  - ") + e.what();
            } catch (const DamagedCorridorException& e) {
                reasons += "\n  - Vehicle " + std::to_string(v->id()) + ": " + e.what();
            } catch (const FuelDepletionException& e) {
                reasons += std::string("\n  - ") + e.what();
            }
        }
        throw InvalidOperationException("No vehicle can serve mission " + std::to_string(missionId) + ":" + reasons);
    } catch (const std::exception& e) {
        failure.success = false;
        failure.message = e.what();
        return failure;
    }
}

DispatchResult DispatchService::dispatchNext(int depotId) {
    rebuildQueue();
    if (queue_.empty()) {
        DispatchResult none;
        none.message = "No pending missions in the dispatch queue";
        return none;
    }
    Mission top = queue_.removeHighest();                                        // highest priority, lowest ID on ties
    DispatchResult result = dispatchMission(top.id(), depotId);
    if (!result.success) queue_.insert(top);                                     // stays pending and queued
    return result;
}

}  // namespace ReliefOps::Logistics
