#pragma once
// DispatchService.h - the transactional dispatch workflow (shared integration point).  [Skeleton: Sarthak, vehicle hooks: Rishi]
//
// Dispatch is ALL-OR-NOTHING:
//   1 VALIDATE (no mutation): mission Pending, depot found, candidate vehicles ranked, evaluateRoute() via base pointer,
//     payload (checkPayload), fuel (checkFuel), stock (hasStock for every supply line).
//   2 SNAPSHOT: DepotSnapshot, VehicleSnapshot, copy of the Mission.
//   3 APPLY: allocate supplies (overloaded allocateSupplies / depot -=), consume fuel, assign vehicle, mission -> Assigned,
//     record the dispatch in the depot.
//   4 PERSIST: FileManager::appendDispatchLog.
//   5 COMMIT: only now update static tonnage counter (cannot fail).
//   If ANY step 1-4 throws, step 2's snapshots are restored, nothing is logged, and the result carries the reason.
#include <string>
#include <vector>
#include "DispatchRecord.h"
#include "DistributionDepot.h"
#include "FileManager.h"
#include "Mission.h"
#include "PriorityDispatchQueue.h"
#include "VehicleFleet.h"

namespace ReliefOps::Logistics {

struct DispatchResult {
    bool success = false;
    int dispatchId = 0;
    int missionId = 0;
    int vehicleId = 0;
    double tonnes = 0.0;
    std::string message;      // success summary or the exception's what() text
};

class DispatchService {
public:
    using MissionQueue = PriorityDispatchQueue<Mission, MissionPriorityComparator>;

    DispatchService(std::vector<Inventory::DistributionDepot>& depots, VehicleFleet& fleet,
                    std::vector<Mission>& missions, FileManager& files);

    void rebuildQueue();                                   // clear + insert every Pending mission (refreshes stale priorities)
    const MissionQueue& queue() const { return queue_; }
    std::size_t queuedCount() const { return queue_.size(); }

    DispatchResult dispatchNext(int depotId);              // removes the highest-priority mission and dispatches it
    DispatchResult dispatchMission(int missionId, int depotId, int preferredVehicleId = 0 /*0 = choose automatically*/);

    int nextDispatchId() const { return nextDispatchId_; }
    void setNextDispatchId(int id) { nextDispatchId_ = id; }

private:
    Inventory::DistributionDepot& findDepot(int depotId);
    // Candidates registered at the depot, available, large enough; tried in order until one passes route/fuel/payload checks.
    std::vector<ReliefVehicle*> rankCandidates(const Mission& mission, const Inventory::DistributionDepot& depot,
                                               int preferredVehicleId) const;
    // Builds the manifest from the mission's supply lines using the depot's unit weights (no mutation).
    TransportManifest buildManifest(const Mission& mission, const Inventory::DistributionDepot& depot) const;
    // Steps 2-5 for one chosen vehicle; throws on failure after restoring snapshots.
    DispatchResult executeTransaction(Mission& mission, Inventory::DistributionDepot& depot, ReliefVehicle& vehicle,
                                      const TransportManifest& manifest);

    std::vector<Inventory::DistributionDepot>& depots_;
    VehicleFleet& fleet_;
    std::vector<Mission>& missions_;
    FileManager& files_;
    MissionQueue queue_;
    int nextDispatchId_ = 1;
};

}  // namespace ReliefOps::Logistics
