// IncidentCommander.cpp - friend class: touches PRIVATE members of ReliefCargo, Mission, DistributionDepot.  [Sarthak]
#include "IncidentCommander.h"
#include <utility>

namespace ReliefOps::Logistics {

IncidentCommander::IncidentCommander(std::string name) : name_(std::move(name)) {}

void IncidentCommander::log(const std::string& entry) { audit_.push_back(name_ + ": " + entry); }

void IncidentCommander::escalateMission(Mission& mission, Priority newPriority) {
    Priority old = mission.priority_;                 // direct private access (friend)
    mission.priority_ = newPriority;                  // bypasses the "Pending only" rule of Mission::setPriority
    log("escalated mission " + std::to_string(mission.id_) + " " + toString(old) + " -> " + toString(newPriority));
}

void IncidentCommander::forceMissionStatus(Mission& mission, MissionStatus status) {
    MissionStatus old = mission.status_;
    mission.status_ = status;                         // bypasses the transition rules of Mission::setStatus
    log("forced mission " + std::to_string(mission.id_) + " status " + toString(old) + " -> " + toString(status));
}

void IncidentCommander::forceStockLevel(Inventory::DistributionDepot& depot, int cargoId, int newQuantity) {
    if (newQuantity < 0) throw InvalidOperationException("Stock level cannot be negative");
    auto it = depot.stock_.find(cargoId);             // direct private access to the depot's stock map
    if (it == depot.stock_.end()) throw InvalidOperationException("Cargo " + std::to_string(cargoId) + " not stocked at depot " + std::to_string(depot.id_));
    int old = it->second.quantity_;                   // direct private access to the cargo quantity
    it->second.quantity_ = newQuantity;
    log("set depot " + std::to_string(depot.id_) + " cargo " + std::to_string(cargoId) + " stock " + std::to_string(old) + " -> " + std::to_string(newQuantity));
}

void IncidentCommander::forceTransfer(Inventory::DistributionDepot& from, Inventory::DistributionDepot& to, int cargoId, int quantity) {
    if (&from == &to) throw InvalidOperationException("Source and target depot are the same");
    if (quantity <= 0) throw InvalidOperationException("Transfer quantity must be positive");
    auto src = from.stock_.find(cargoId);
    if (src == from.stock_.end()) throw InvalidOperationException("Source depot does not stock cargo " + std::to_string(cargoId));
    if (src->second.quantity_ < quantity)
        throw InsufficientStockException(cargoId, quantity, src->second.quantity_);      // even an override cannot create supplies
    Inventory::ReliefCargo moved = src->second;
    moved.quantity_ = quantity;
    src->second.quantity_ -= quantity;
    auto dst = to.stock_.find(cargoId);
    if (dst == to.stock_.end()) to.stock_.emplace(cargoId, moved);                       // normal flow would first require addCargo
    else dst->second.quantity_ += quantity;
    log("transferred " + std::to_string(quantity) + " x cargo " + std::to_string(cargoId) + " depot " + std::to_string(from.id_) + " -> " + std::to_string(to.id_));
}

}  // namespace ReliefOps::Logistics
