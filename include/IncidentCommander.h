#pragma once
// IncidentCommander.h - friend class that may override access barriers during critical triage.  [Owner: Sarthak]
// Friend of ReliefCargo, Mission and DistributionDepot: it reads/writes their PRIVATE members directly,
// bypassing the normal rules (status-transition checks, restock-only paths), and keeps an audit trail.
#include <string>
#include <vector>
#include "DistributionDepot.h"
#include "Mission.h"
#include "ReliefCargo.h"

namespace ReliefOps::Logistics {

class IncidentCommander {
public:
    explicit IncidentCommander(std::string name = "Incident Commander");

    void escalateMission(Mission& mission, Priority newPriority);                       // works at any status
    void forceMissionStatus(Mission& mission, MissionStatus status);                    // skips transition rules
    void forceStockLevel(Inventory::DistributionDepot& depot, int cargoId, int newQuantity);   // direct set (>= 0)
    void forceTransfer(Inventory::DistributionDepot& from, Inventory::DistributionDepot& to,
                       int cargoId, int quantity);                                      // creates item at target if absent

    const std::vector<std::string>& auditTrail() const { return audit_; }
    std::size_t overrideCount() const { return audit_.size(); }
    const std::string& name() const { return name_; }

private:
    void log(const std::string& entry);
    std::string name_;
    std::vector<std::string> audit_;
};

}  // namespace ReliefOps::Logistics
